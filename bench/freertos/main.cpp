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
 * the same measurements against FreeRTOS
 *
 * one object, CBench, owns every group, as on the side of microPlasma. here
 * the tasks are created in Initialize(), called by main() before
 * vTaskStartScheduler() - the usual form in FreeRTOS. the runner, the least
 * urgent task, lets the groups run one after the other, prints their results
 * with the same names as microPlasma and ends the program with END.
 *
 * a measurement that has no counterpart in FreeRTOS is left out, not built
 * after: what is not printed stays empty in the tables.
 *
 * switches, set by run.sh:
 *   BENCH_CLOCK    120 or 80 (MHz), 120 unless given
 *   BENCH_SELECT   the image for the queue sets
 *   BENCH_TICK     the image for the cost of a tick
 *
 ******************************************************************************/
#include <cstdio>
#include <cstdlib>
#include "measure.hpp"
#include "rtos.hpp"
#include "f1_switch.hpp"
#include "f2_interrupt.hpp"
#include "f3_primitives.hpp"
#include "f4_transfer.hpp"
#include "f5_select.hpp"
#include "f6_time.hpp"
#include "f7_scaling.hpp"
#include "f8_sizes.hpp"
#include "f9_locks.hpp"
#include "f10_heap.hpp"

#ifndef BENCH_CLOCK
#define BENCH_CLOCK 120
#endif

#if !defined( BENCH_SELECT ) && !defined( BENCH_TICK )
#define BENCH_BASE
#endif

class CBench
{
    public:
        static constexpr uint32_t RUNNER = 30;      // priority of microPlasma, as there
        static constexpr uint32_t STACK  = 512;     // in 32-bit words: printf() needs it

    public:
        /*
         * creates the objects and tasks of every group: called by main()
         * before vTaskStartScheduler(), the usual form in FreeRTOS
         */
        void Initialize()
        {
        #if defined( BENCH_TICK )
            _time.Initialize();
        #elif defined( BENCH_SELECT )
            _select.Initialize();
        #else
            _switch.Initialize();
            _interrupt.Initialize();
            _primitives.Initialize();
            _transfer.Initialize();
            _locks.Initialize();
            _time.Initialize();
        #endif

            _runner.Create<CBench, &CBench::run>( this, rtos::priority( RUNNER ), STACK, false );
        }

    private:
        void run()
        {
            bench::start();

            bench::print( "bench clock %u MHz, configuration %s, kernel FreeRTOS %s\n", (unsigned) ( SystemCoreClock / 1000000u ),
            #if defined( BENCH_TICK )
                          "tick",
            #elif defined( BENCH_SELECT )
                          "select",
            #else
                          "base",
            #endif
                          tskKERNEL_VERSION_NUMBER );
            bench::print( "bench counter overhead %u cycles, taken off every value\n", (unsigned) bench::overhead() );
            bench::flush();

            /*
             * the results of a group are written when it is done: what was
             * measured is out even if a later group should hang
             */
        #if defined( BENCH_TICK )
            _time.RunTick();        bench::flush();
        #elif defined( BENCH_SELECT )
            _select.Run();          bench::flush();
            _sizes.Run();           bench::flush();
        #else
            _switch.Run();          bench::flush();
            _interrupt.Run();       bench::flush();
            _primitives.Run();      bench::flush();
            _transfer.Run();        bench::flush();
            _locks.Run();           bench::flush();
            _heap.Run();            bench::flush();
            _time.Run();            bench::flush();
            _scaling.Run();         bench::flush();
            _sizes.Run();           bench::flush();
        #endif

            bench::print( "END\n" );
            bench::flush();
            std::_Exit( 0 );
        }

    private:
    #ifdef BENCH_BASE
        CSwitch     _switch;
        CInterrupt  _interrupt;
        CPrimitives _primitives;
        CTransfer   _transfer;
        CLocks      _locks;
        CHeap       _heap;
        CScaling    _scaling;
    #endif
    #ifdef BENCH_SELECT
        CSelect     _select;
    #endif
        CTime       _time;
        CSizes      _sizes;
        rtos::task  _runner;
};

static CBench theBench;

int main()
{
    board::setup( BENCH_CLOCK );

    theBench.Initialize();
    vTaskStartScheduler();
}
