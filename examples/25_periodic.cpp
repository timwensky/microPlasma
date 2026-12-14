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
 * EXAMPLE 25: a period without drift
 *******************************************************************************
 *
 * a sampler reads a sensor every 10 ticks. the reading itself takes a few
 * ticks, different each time.
 *
 * what it shows:
 *   - DelayUntil( waketime, period ) sleeps until waketime + period and moves
 *     waketime on: the loop keeps its beat, however long its own work takes
 *   - Delay( period ) instead would add the work to every period
 *   - when the work overruns a period, DelayUntil() returns TIMEOUT at once
 *     and starts the period anew from now
 *   - the periodic loop as a member function of its class; waketime is a
 *     local of the loop, the beats are members
 *
 * the tasks are made in the constructors of global objects: microPlasma is
 * up before main(), and no task runs before mP::kernel::Run() (example 02,
 * user manual §3.10)
 *
 * config: (none)
 *
 ******************************************************************************/
#include "microPlasma.hpp"
#include "example.hpp"

using namespace microPlasma;

class CSampler
{
    public:
        static constexpr uint32_t PRIORITY = 10;
        static constexpr uint32_t PERIOD   = 10;
        static constexpr uint32_t ROUNDS   = 5;

    public:
        CSampler():
            _task( [this]( mP::task *, void * ) { sample(); }, PRIORITY, example::STACK )
        {
        }

        mT::result Ended( uint32_t timeout )    { return( _task.Wait( timeout ) ); }
        uint32_t   Beat( uint32_t i ) const     { return( _beats[i] ); }
        uint32_t   Overrun() const              { return( _overrun ); }

    private:
        /*
         * reading takes some ticks: it waits, as a sensor would make it
         */
        void read( uint32_t ticks )
        {
            mP::task::Delay( ticks );
        }

        void sample()
        {
            uint32_t waketime = mP::kernel::Ticks();

            for( uint32_t i = 0; i < ROUNDS; ++i )
            {
                read( 1 + i );                                  // 1 to 5 ticks, different each time
                mP::task::DelayUntil( waketime, PERIOD );
                _beats[i] = mP::kernel::Ticks();
            }

            /*
             * one round with more work than the period
             */
            read( 15 );

            if( mP::task::DelayUntil( waketime, PERIOD ) == mT::result::TIMEOUT )
            {
                _overrun = mP::kernel::Ticks() - waketime;      // 0: the period starts anew from now
            }
        }

    private:
        uint32_t _beats[ROUNDS] = {};
        uint32_t _overrun       = UINT32_MAX;
        mP::task _task;
};

class CChecker
{
    public:
        static constexpr uint32_t PRIORITY = 20;

    public:
        CChecker( CSampler& sampler ):
            _sampler( sampler ),
            _task( [this]( mP::task *, void * ) { check(); }, PRIORITY, example::STACK )
        {
        }

    private:
        void check()
        {
            _sampler.Ended( 200 );

            bool even = true;

            for( uint32_t i = 1; i < CSampler::ROUNDS; ++i )
            {
                even = even && ( _sampler.Beat( i ) - _sampler.Beat( i - 1 ) == CSampler::PERIOD );
            }

            expect( even,                     "every beat 10 ticks after the one before, whatever the work took" );
            expect( _sampler.Overrun() == 0,  "the overrun round returned TIMEOUT at once, waketime is now" );

            finish();
        }

    private:
        CSampler& _sampler;
        mP::task  _task;
};

CSampler sampler;
CChecker checker( sampler );

int main()
{
    mP::kernel::Run();
}
