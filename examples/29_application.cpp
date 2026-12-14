/*******************************************************************************
 * Copyright (c) 2026 Tim Wensky
 *
 * SPDX-License-Identifier: MIT
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to
 * deal in the Software without restriction, including without limitation the
 * rights to use, copy, modify, merge, publish, distribute, sublicense, and/or
 * sell copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
 * FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS
 * IN THE SOFTWARE.
 ******************************************************************************/

/*******************
 * EXAMPLE 29: an application class
 *******************************************************************************
 *
 * the frame of a firmware: one class owns every task of the application and
 * what they share. a sensor task samples, a logger task takes the samples, a
 * control task runs the application and shuts it down in order.
 *
 * what it shows:
 *   - the object exists before main(), its tasks are set up later in
 *     Initialize(): main() decides when - after the hardware, here after the
 *     settings, which choose the sampling period and whether there is a logger
 *     at all. what does not depend on them, the queue, is made in the
 *     constructor
 *   - a member mP::task without a worker is set up with operator (): the same
 *     arguments as the constructor
 *   - per task its constants in a namespace of its own, its worker a member
 *     function, its name set with Name()
 *   - the tasks to be ended are kept in a list. shutting down aborts them
 *     all, then waits for each one: every worker loop is
 *     while( !mP::task::Aborted() ), so every wait ends and every loop leaves
 *
 * config: mP_SUPPORT_TASK_ABORT=1 mP_SUPPORT_TASK_NAME=12
 *
 ******************************************************************************/
#include "microPlasma.hpp"
#include "example.hpp"

using namespace microPlasma;

namespace app
{
    namespace sensor
    {
        constexpr uint32_t PRIORITY    = 12;
        constexpr size_t   STACK_DEPTH = example::STACK;
    }

    namespace logger
    {
        constexpr uint32_t PRIORITY    = 10;
        constexpr size_t   STACK_DEPTH = example::STACK;
        constexpr uint32_t QUEUE_SIZE  = 8;
    }

    namespace control
    {
        constexpr uint32_t PRIORITY    = 20;
        constexpr size_t   STACK_DEPTH = example::STACK;
        constexpr uint32_t RUNTIME     = 60;      // ticks before the shutdown
        constexpr uint32_t TASK_END    = 10;      // ticks a task may take to end
    }

    /*
     * what the application reads at start, from nonvolatile memory for instance
     */
    struct settings_t
    {
        uint32_t period;
        bool     log;
    };
}

class CApplication
{
    public:
        CApplication():
            _samples( app::logger::QUEUE_SIZE )
        {
        }

        void Initialize()
        {
            _settings = readSettings();

            _taskSensor ( [this]( mP::task *task_p, void *arg_p ) { taskSensor( task_p, arg_p ); },
                          app::sensor::PRIORITY,
                          app::sensor::STACK_DEPTH );
            _taskSensor.Name( "Sensor" );
            _awaitable[_count++] = &_taskSensor;

            if( _settings.log )
            {
                _taskLogger( [this]( mP::task *task_p, void *arg_p ) { taskLogger( task_p, arg_p ); },
                             app::logger::PRIORITY,
                             app::logger::STACK_DEPTH );
                _taskLogger.Name( "Logger" );
                _awaitable[_count++] = &_taskLogger;
            }

            /*
             * the control task is not in the list: it is the one that shuts down
             */
            _taskControl( [this]( mP::task *task_p, void *arg_p ) { taskControl( task_p, arg_p ); },
                          app::control::PRIORITY,
                          app::control::STACK_DEPTH );
            _taskControl.Name( "Control" );
        }

    private:
        static app::settings_t readSettings()
        {
            app::settings_t settings = { 5, true };

            return( settings );
        }

        void taskSensor( mP::task *, void * )
        {
            uint32_t waketime = mP::kernel::Ticks();
            uint32_t value    = 0;

            while( !mP::task::Aborted() )
            {
                _samples.Send( ++value );       // waits while the queue is full - until the abort
                mP::task::DelayUntil( waketime, _settings.period );
            }
        }

        void taskLogger( mP::task *, void * )
        {
            uint32_t value;

            while( !mP::task::Aborted() )
            {
                if( _samples.Receive( value ) == mT::result::OK )   // no timeout: only the abort ends it
                {
                    ++_logged;
                }
            }
        }

        void taskControl( mP::task *, void * )
        {
            mP::task::Delay( app::control::RUNTIME );       // the application runs

            shutdown();

            expect( _count == 2,     "two tasks were in the list, the settings asked for the logger" );
            expect( _ended == _count, "each one left its loop and ended in time" );
            expect( _logged >= ( app::control::RUNTIME / _settings.period ) - 1,
                                     "the logger took a sample every period" );

            finish();
        }

        /*
         * abort all, then wait for each - in two loops, so the tasks end side by
         * side and not one after the other
         */
        void shutdown()
        {
            for( uint32_t i = 0; i < _count; ++i )
            {
                _awaitable[i]->Abort();
            }

            for( uint32_t i = 0; i < _count; ++i )
            {
                if( _awaitable[i]->Wait( app::control::TASK_END ) == mT::result::OK )
                {
                    std::printf( "ended: %s\n", _awaitable[i]->Name() );
                    ++_ended;
                }
            }
        }

    private:
        app::settings_t     _settings = {};
        mP::queue<uint32_t> _samples;
        uint32_t            _logged = 0;
        uint32_t            _ended  = 0;

        mP::task           *_awaitable[2] = {};
        uint32_t            _count        = 0;

        mP::task            _taskSensor;            // no worker yet: set up in Initialize()
        mP::task            _taskLogger;
        mP::task            _taskControl;
};

static CApplication theApp;

int main()
{
    theApp.Initialize();
    mP::kernel::Run();
}
