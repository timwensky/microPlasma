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
 * F7: does a task switch of FreeRTOS cost more when more priorities hold
 * ready tasks? - the counterpart of G7
 *
 * two tasks at priority 1 of microPlasma hand the processor to each other
 * with taskYIELD(). it only pends PendSV, as G7 does with invokeScheduler();
 * besides them 0, 1, 7 or 27 further tasks are ready, each on a priority of
 * its own below. configUSE_PORT_OPTIMISED_TASK_SELECTION finds the most
 * urgent ready priority with CLZ, as microPlasma does.
 *
 * to set this up the caller raises its own priority to the most urgent for
 * the time, as in G7
 *
 ******************************************************************************/
#ifndef __BENCH_F7_SCALING_HPP__
#define __BENCH_F7_SCALING_HPP__

#include "measure.hpp"
#include "rtos.hpp"

class CScaling
{
    public:
        static constexpr uint32_t PAIR  = 1;        // priority of microPlasma, as in G7
        static constexpr uint32_t STACK = 256;

    public:
        void Run()
        {
            const uint32_t counts[] = { 0, 1, 7, 27 };
            const char    *names[]  = { "scaling.1_priority", "scaling.2_priorities", "scaling.8_priorities", "scaling.28_priorities" };
            UBaseType_t    own      = uxTaskPriorityGet( nullptr );

            vTaskPrioritySet( nullptr, rtos::priority( 0 ) );

            for( uint32_t k = 0; k < 4; ++k )
            {
                TaskHandle_t ready[27];

                for( uint32_t i = 0; i < counts[k]; ++i )
                {
                    xTaskCreate( []( void * ) { while( true ) { taskYIELD(); } },
                                 "ready", configMINIMAL_STACK_SIZE, nullptr, rtos::priority( PAIR + 1 + i ), &ready[i] );
                }

                _s    = bench::sample();
                _done = false;

                _ping.Create<CScaling, &CScaling::measure>( this, rtos::priority( PAIR ), STACK, false );
                _pong.Create<CScaling, &CScaling::partner>( this, rtos::priority( PAIR ), STACK, false );

                _ping.Wait();                   // the caller waits: the pair runs, the others stay ready
                _pong.Wait();

                for( uint32_t i = 0; i < counts[k]; ++i )
                {
                    vTaskDelete( ready[i] );
                }

                bench::report( names[k], _s );
            }

            vTaskPrioritySet( nullptr, own );
        }

    private:
        void measure()
        {
            for( uint32_t i = 0; i < bench::RUNS; ++i )
            {
                uint32_t t0 = bench::cycles();
                taskYIELD();
                _s.add( ( bench::cycles() - t0 + bench::overhead() ) / 2 );
            }

            _done = true;
        }

        void partner()
        {
            while( !_done )
            {
                taskYIELD();
            }
        }

    private:
        volatile bool _done = false;
        bench::sample _s;
        rtos::task    _ping;
        rtos::task    _pong;
};

#endif
