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
 * FILE DESCRIPTION
 *******************************************************************************
 *
 * G6: time
 *
 * in the tickless configuration, where the application counts the ticks:
 *   tick.<n>_waiting       one ExecuteTick() while n tasks wait with a long
 *                          timeout, n = 0, 1, 8, 32
 *
 * in the base configuration, with the SysTick:
 *   time.delayuntil        the time between two wake-ups of DelayUntil( 1 ),
 *                          in cycles: the mean is one tick, the spread is the
 *                          jitter
 *   time.timer             the same between two callbacks of a timer with a
 *                          period of one tick
 *
 ******************************************************************************/
#ifndef __BENCH_G6_TIME_HPP__
#define __BENCH_G6_TIME_HPP__

#include "measure.hpp"

class CTime
{
    public:
        static constexpr uint32_t PERIODIC = 3;     // the task and the timer measured
        static constexpr uint32_t SLEEPER  = 20;    // the tasks waiting during a tick
        static constexpr size_t   STACK    = 256;

        /*
         * the periodic task ends with this group: SHORT_LIVED puts its control
         * block and stack at the dynamic end of the heap, so nothing it gives
         * back lies in front of the large free block (see G10)
         */
        static constexpr mT::create CREATE = mT::create::TASK_SUSPENDED | mT::create::SHORT_LIVED;

    public:
        CTime():
            _periodic( [this]( mP::task *, void * ) { periodic(); }, PERIODIC, STACK, CREATE ),
            _timer   ( [this] { timer(); }, PERIODIC, STACK, 1 )
        {
        }

    #if ( mP_TICKLESS_MODE != 0 )
        void RunTick()
        {
            const uint32_t counts[] = { 0, 1, 8, 32 };
            const char    *names[]  = { "tick.0_waiting", "tick.1_waiting", "tick.8_waiting", "tick.32_waiting" };
            mP::task      *sleepers[32];
            uint32_t       made = 0;

            for( uint32_t k = 0; k < 4; ++k )
            {
                while( made < counts[k] )
                {
                    sleepers[made++] = mP::task::Run( []( mP::task *, void * ) { mP::task::Delay( 1000000000u ); },
                                                      SLEEPER, mP_MINIMUM_STACK_SIZE, mT::create::SHORT_LIVED );
                }

                bench::sample s;

                bench::time( s, [] { mP::kernel::ExecuteTick(); } );
                bench::report( names[k], s );
            }

            for( uint32_t i = 0; i < made; ++i )
            {
                mP::task::Delete( sleepers[i] );
            }
        }
    #else
        void Run()
        {
            _periodic.Resume();
            _periodic.Wait();

            _timer.Start();

            while( _timer.IsStarted() )
            {
                mP::task::Delay( 10 );
            }

            bench::report( "time.delayuntil", _delayUntil );
            bench::report( "time.timer",      _timerInterval );
        }
    #endif

    private:
        void periodic()
        {
            uint32_t waketime = mP::kernel::Ticks();
            uint32_t last     = 0;

            for( uint32_t i = 0; i <= bench::RUNS; ++i )
            {
                mP::task::DelayUntil( waketime, 1 );

                uint32_t now = bench::cycles();

                if( i != 0 )
                {
                    _delayUntil.add( now - last + bench::overhead() );
                }

                last = now;
            }
        }

        void timer()
        {
            uint32_t now = bench::cycles();

            if( _timerCalls != 0 )
            {
                _timerInterval.add( now - _timerLast + bench::overhead() );
            }

            _timerLast = now;

            if( ++_timerCalls > bench::RUNS )
            {
                mP::timer::StopSelf();
            }
        }

    private:
        bench::sample _delayUntil;
        bench::sample _timerInterval;
        uint32_t      _timerLast  = 0;
        uint32_t      _timerCalls = 0;

        mP::task      _periodic;
        mP::timer     _timer;
};

#endif
