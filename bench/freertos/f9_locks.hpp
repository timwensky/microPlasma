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
 * F9: locks with a waiting task in FreeRTOS - the counterpart of G9
 *
 *   contention.lock_*        a mutex: FreeRTOS lifts the holder to the priority
 *                            of the waiting task (priority inheritance), as
 *                            mP::lock lets it run in that task's place
 *   contention.mutexslim_*   a binary semaphore used as a lock: no inheritance,
 *                            as with mP::mutexslim
 *
 * measured as in G9, see there, with the same priorities
 *
 ******************************************************************************/
#ifndef __BENCH_F9_LOCKS_HPP__
#define __BENCH_F9_LOCKS_HPP__

#include "measure.hpp"
#include "rtos.hpp"

class CLocks
{
    public:
        static constexpr uint32_t HIGH  = 5;        // priorities of microPlasma, as in G9
        static constexpr uint32_t MID   = 6;
        static constexpr uint32_t LOW   = 7;
        static constexpr uint32_t STACK = 256;
        static constexpr uint32_t WORK  = 3000;
        static constexpr uint32_t HOLD  = 500;

    public:
        void Initialize()
        {
            _lock[LOCK] = xSemaphoreCreateMutex();
            _lock[SLIM] = xSemaphoreCreateBinary();
            xSemaphoreGive( _lock[SLIM] );              // free at first, as a lock is
            _go         = xSemaphoreCreateCounting( 0xFFFFFFFFu, 0 );
            _work       = xSemaphoreCreateCounting( 0xFFFFFFFFu, 0 );

            _high.Create<CLocks, &CLocks::high>( this, rtos::priority( HIGH ), STACK );
            _mid .Create<CLocks, &CLocks::mid> ( this, rtos::priority( MID ),  STACK );
            _low .Create<CLocks, &CLocks::low> ( this, rtos::priority( LOW ),  STACK );
        }

        void Run()
        {
            _high.Resume();                 // more urgent than the caller: runs at once and waits
            _mid.Resume();
            _low.Resume();
            _low.Wait();
            _high.Wait();
            _mid.Wait();

            bench::report( "contention.lock_substitute",     _block[LOCK] );
            bench::report( "contention.lock_handoff",        _handoff[LOCK] );
            bench::report( "contention.lock_inversion",      _inversion[LOCK] );
            bench::report( "contention.mutexslim_block",     _block[SLIM] );
            bench::report( "contention.mutexslim_handoff",   _handoff[SLIM] );
            bench::report( "contention.mutexslim_inversion", _inversion[SLIM] );
        }

    private:
        enum kind_t { LOCK, SLIM, KINDS };

        void low()
        {
            for( uint32_t k = 0; k < KINDS; ++k )
            {

                for( uint32_t inversion = 0; inversion < 2; ++inversion )
                {

                    for( uint32_t i = 0; i < bench::RUNS; ++i )
                    {
                        xSemaphoreTake( _lock[k], portMAX_DELAY );
                        xSemaphoreGive( _go );          // H runs at once and asks for the lock
                        _resumed = bench::cycles();     // L again: lifted to the priority of H, or H waits

                        if( inversion != 0 )
                        {
                            xSemaphoreGive( _work );    // M wakes: it runs now only if L is not lifted
                            bench::spin( HOLD );
                        }

                        _released = bench::cycles();
                        xSemaphoreGive( _lock[k] );     // H takes the lock and runs at once
                    }

                }

            }
        }

        void high()
        {
            for( uint32_t k = 0; k < KINDS; ++k )
            {

                for( uint32_t inversion = 0; inversion < 2; ++inversion )
                {

                    for( uint32_t i = 0; i < bench::RUNS; ++i )
                    {
                        xSemaphoreTake( _go, portMAX_DELAY );

                        uint32_t t0 = bench::cycles();
                        xSemaphoreTake( _lock[k], portMAX_DELAY );
                        uint32_t t1 = bench::cycles();
                        xSemaphoreGive( _lock[k] );

                        if( inversion != 0 )
                        {
                            _inversion[k].add( t1 - t0 );
                        }
                        else
                        {
                            _block[k].add( _resumed - t0 );
                            _handoff[k].add( t1 - _released );
                        }
                    }

                }

            }
        }

        void mid()
        {
            for( uint32_t i = 0; i < KINDS * bench::RUNS; ++i )
            {
                xSemaphoreTake( _work, portMAX_DELAY );
                bench::spin( WORK );
            }
        }

    private:
        volatile uint32_t _resumed  = 0;
        volatile uint32_t _released = 0;

        bench::sample     _block[KINDS];
        bench::sample     _handoff[KINDS];
        bench::sample     _inversion[KINDS];

        SemaphoreHandle_t _lock[KINDS] = { nullptr, nullptr };
        SemaphoreHandle_t _go          = nullptr;
        SemaphoreHandle_t _work        = nullptr;

        rtos::task        _high;
        rtos::task        _mid;
        rtos::task        _low;
};

#endif
