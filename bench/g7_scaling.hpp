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
 * G7: does a task switch cost more when more priorities hold ready tasks?
 *
 * two tasks at priority 1 hand the processor to each other. each invokes the
 * scheduler as every primitive does it: invokeScheduler() under
 * LockScheduler(), the switch happens when the lock opens. Yield() would add
 * the search for the successor it does itself. besides the two, 0, 1, 7 or
 * 27 further tasks are ready, each on a priority of its own below; they never
 * run while the pair works. the scheduler finds the most urgent ready priority
 * with one instruction (CLZ), so the cost should stay the same.
 *
 * to set this up the caller raises its own priority to 0 for the time: the
 * further tasks are more urgent than its usual priority and would otherwise
 * run at once
 *
 ******************************************************************************/
#ifndef __BENCH_G7_SCALING_HPP__
#define __BENCH_G7_SCALING_HPP__

#include "measure.hpp"

class CScaling
{
    private:
        /*
         * invokeScheduler() is protected in mC::microCore, the measurement
         * reaches it through a class derived from it
         */
        class scheduler: public mC::microCore
        {
            public:
                /*
                 * as every primitive does it: PendSV pended under a lock, the
                 * switch happens when the lock opens
                 */
                static void invoke()
                {
                    LockScheduler()
                        invokeScheduler();
                    UnlockScheduler();
                }

        };

    public:
        static constexpr uint32_t PAIR  = 1;
        static constexpr size_t   STACK = 256;

    public:
        void Run()
        {
            const uint32_t counts[] = { 0, 1, 7, 27 };
            const char    *names[]  = { "scaling.1_priority", "scaling.2_priorities", "scaling.8_priorities", "scaling.28_priorities" };
            uint32_t       own      = mP::task::GetOwnPriority();

            mP::task::SetOwnPriority( 0 );

            for( uint32_t k = 0; k < 4; ++k )
            {
                mP::task *ready[27];

                for( uint32_t i = 0; i < counts[k]; ++i )
                {
                    ready[i] = mP::task::Run( []( mP::task *, void * ) { while( true ) { scheduler::invoke(); } },
                                              PAIR + 1 + i, mP_MINIMUM_STACK_SIZE, mT::create::SHORT_LIVED );
                }

                bench::sample s;

                _done = false;

                mP::task ping( [this, &s]( mP::task *, void * ) { measure( s ); }, PAIR, STACK, mT::create::SHORT_LIVED );
                mP::task pong( [this]( mP::task *, void * ) { partner(); },    PAIR, STACK, mT::create::SHORT_LIVED );

                ping.Wait();                    // the caller waits: the pair runs, the others stay ready
                pong.Wait();

                for( uint32_t i = 0; i < counts[k]; ++i )
                {
                    mP::task::Delete( ready[i] );
                }

                bench::report( names[k], s );
            }

            mP::task::SetOwnPriority( own );
        }

    private:
        /*
         * half of the time from before invoke() to the line behind it,
         * measured within one task: the partner runs in between and invokes
         * the scheduler as well
         */
        void measure( bench::sample& s )
        {
            for( uint32_t i = 0; i < bench::RUNS; ++i )
            {
                uint32_t t0 = bench::cycles();
                scheduler::invoke();
                s.add( ( bench::cycles() - t0 + bench::overhead() ) / 2 );
            }

            _done = true;
        }

        void partner()
        {
            while( !_done )
            {
                scheduler::invoke();
            }
        }

    private:
        volatile bool _done = false;
};

#endif
