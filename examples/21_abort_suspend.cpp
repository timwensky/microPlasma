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
 * EXAMPLE 21: aborting, suspending, resuming a task
 *******************************************************************************
 *
 * what it shows:
 *   - Abort( task ): a task that waits stops waiting, its wait returns ABORT;
 *     a task that runs gets ABORT from its next wait. a task is aborted once
 *   - Aborted() tells the task - a worker loop of the form
 *     while( !mP::task::Aborted() ) { ... } ends when the task is aborted
 *   - DeferAbort() / RestoreAbort(): code that must finish what it began
 *     repeats a wait that ended with ABORT, and so uses the abort up. between
 *     the pair it is kept: behind RestoreAbort() the next wait returns ABORT,
 *     as if the abort had come only then
 *   - Suspend() / Resume(): a suspended task does not run until Resume()
 *
 * each task lives in a class of its own; the controller drives them through
 * their methods
 *
 * the tasks are made in the constructors of global objects: microPlasma is
 * up before main(), and no task runs before mP::kernel::Run() (example 02,
 * user manual §3.10)
 *
 * config: mP_SUPPORT_TASK_ABORT=1
 *
 ******************************************************************************/
#include "microPlasma.hpp"
#include "example.hpp"

using namespace microPlasma;

/*
 * works on jobs until it is aborted
 */
class CWorker
{
    public:
        static constexpr uint32_t PRIORITY = 10;

    public:
        CWorker():
            _jobs( 4 ),
            _task( [this]( mP::task *, void * ) { work(); }, PRIORITY, example::STACK )
        {
        }

        void       Abort()                     { _task.Abort(); }
        mT::result Ended( uint32_t timeout )   { return( _task.Wait( timeout ) ); }
        mT::result LastWait() const            { return( _lastWait ); }
        bool       Knew() const                { return( _knew ); }

    private:
        void work()
        {
            int job;

            while( !mP::task::Aborted() )
            {
                _lastWait = _jobs.Receive( job );       // no timeout: only the abort ends it
            }

            _knew = true;                               // Aborted() said so: the loop ended
        }

    private:
        mP::queue<int> _jobs;
        mT::result     _lastWait = mT::result::OK;
        bool           _knew     = false;
        mP::task       _task;
};

/*
 * aborted in a section that must be finished
 */
class CFinisher
{
    public:
        static constexpr uint32_t PRIORITY = 11;

    public:
        CFinisher():
            _task( [this]( mP::task *, void * ) { finishWork(); }, PRIORITY, example::STACK )
        {
        }

        void Go()        { _step.Pulse(); }
        void Abort()     { _task.Abort(); }

        mT::result InSection() const { return( _inSection ); }
        mT::result Repeated() const  { return( _repeated ); }
        mT::result Behind() const    { return( _behind ); }

    private:
        void finishWork()
        {
            _step.Wait( 100 );                          // the controller lets it go

            bool deferred = mP::task::DeferAbort();

            _inSection = _step.Wait( 10 );              // the abort comes meanwhile: ABORT
            _repeated  = _step.Wait( 10 );              // finishing, it waits once more: TIMEOUT

            mP::task::RestoreAbort( deferred );

            _behind    = _step.Wait( 10 );              // the kept abort: ABORT
        }

    private:
        mP::event  _step;
        mT::result _inSection = mT::result::OK;
        mT::result _repeated  = mT::result::OK;
        mT::result _behind    = mT::result::OK;
        mP::task   _task;
};

/*
 * counts, a step per tick
 */
class CCounter
{
    public:
        static constexpr uint32_t PRIORITY = 12;

    public:
        CCounter():
            _task( [this]( mP::task *, void * ) { count(); }, PRIORITY, example::STACK )
        {
        }

        void     Suspend()      { _task.Suspend(); }
        void     Resume()       { _task.Resume(); }
        uint32_t Rounds() const { return( _rounds ); }

    private:
        [[noreturn]] void count()
        {
            while( true )
            {
                ++_rounds;
                mP::task::Delay( 1 );
            }
        }

    private:
        volatile uint32_t _rounds = 0;
        mP::task          _task;
};

class CController
{
    public:
        static constexpr uint32_t PRIORITY = 20;

    public:
        CController( CWorker& worker, CFinisher& finisher, CCounter& counter ):
            _worker  ( worker ),
            _finisher( finisher ),
            _counter ( counter ),
            _task( [this]( mP::task *, void * ) { control(); }, PRIORITY, example::STACK )
        {
        }

    private:
        void control()
        {
            /*
             * an abort ends a wait, and the worker loop
             */
            _worker.Abort();
            expect( _worker.Ended( 10 ) == mT::result::OK, "the aborted worker left its loop and ended" );
            expect( _worker.LastWait() == mT::result::ABORT, "its wait returned ABORT" );
            expect( _worker.Knew(),                          "and Aborted() ended the loop" );

            /*
             * an abort kept for later
             */
            _finisher.Go();                                 // the finisher enters its section
            _finisher.Abort();
            mP::task::Delay( 40 );
            expect( _finisher.InSection() == mT::result::ABORT,  "in the section the abort ended the wait" );
            expect( _finisher.Repeated() == mT::result::TIMEOUT, "the wait was repeated, and that one ran normally" );
            expect( _finisher.Behind() == mT::result::ABORT,     "behind RestoreAbort() the next wait got the abort that was kept" );

            /*
             * suspend and resume
             */
            _counter.Suspend();
            uint32_t before = _counter.Rounds();
            mP::task::Delay( 10 );
            expect( _counter.Rounds() == before, "a suspended task does not run" );
            _counter.Resume();
            mP::task::Delay( 10 );
            expect( _counter.Rounds() > before,  "after Resume() it runs again" );

            finish();
        }

    private:
        CWorker&   _worker;
        CFinisher& _finisher;
        CCounter&  _counter;
        mP::task   _task;
};

CWorker     worker;
CFinisher   finisher;
CCounter    counter;
CController controller( worker, finisher, counter );

int main()
{
    mP::kernel::Run();
}
