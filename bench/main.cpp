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
 * the measurements of microPlasma
 *
 * one object, CBench, owns every group of measurements. its constructor runs
 * before main() and creates the tasks of all groups - microPlasma brings
 * itself up before main(), so a task can be created in a constructor. main()
 * only sets the board up and starts the kernel. the runner, the least urgent
 * task, lets the groups run one after the other, prints their results and
 * ends the program with END.
 *
 * switches, set by run.sh:
 *   BENCH_CLOCK    120 or 80 (MHz), 120 unless given
 *   BENCH_SIM      a run in the simulator: no clock setup, no measurement of
 *                  interrupts - only the flow is checked, the numbers mean
 *                  nothing there
 *
 ******************************************************************************/
#include <cstdio>
#include <cstdlib>
#include "microPlasma.hpp"
#include "measure.hpp"
#include "g1_switch.hpp"
#ifndef BENCH_SIM
#include "g2_interrupt.hpp"
#endif
#include "g3_primitives.hpp"
#include "g4_transfer.hpp"
#include "g5_select.hpp"
#include "g6_time.hpp"
#include "g7_scaling.hpp"
#include "g8_sizes.hpp"
#include "g9_locks.hpp"
#include "g10_heap.hpp"

#ifndef BENCH_CLOCK
#define BENCH_CLOCK 120
#endif

class CBench
{
    public:
        static constexpr uint32_t RUNNER = 30;      // less urgent than every measurement
        static constexpr size_t   STACK  = 512;     // in 32-bit words: printf() needs it

    public:
        CBench():
            _runner( [this]( mP::task *, void * ) { run(); }, RUNNER, STACK )
        {
        }

    private:
        void run()
        {
            bench::start();

            bench::print( "bench clock %u MHz, configuration %s%s\n", (unsigned) ( SystemCoreClock / 1000000u ),
            #if ( mP_TICKLESS_MODE != 0 )
                          "tickless",
            #elif ( mP_SUPPORT_SELECT != 0 )
                          "select",
            #else
                          "base",
            #endif
            #ifdef BENCH_SIM
                          " (simulator: the numbers mean nothing)"
            #else
                          ""
            #endif
                        );
            bench::print( "bench counter overhead %u cycles, taken off every value\n", (unsigned) bench::overhead() );
            bench::flush();

            /*
             * the results of a group are written when it is done: what was
             * measured is out even if a later group should hang
             */
        #if ( mP_TICKLESS_MODE != 0 )
            _time.RunTick();        bench::flush();
        #elif ( mP_SUPPORT_SELECT != 0 )
            _select.Run();          bench::flush();
            _sizes.Run();           bench::flush();
        #else
            _switch.Run();          bench::flush();
          #ifndef BENCH_SIM
            _interrupt.Run();       bench::flush();
          #endif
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
        CSwitch     _switch;
    #ifndef BENCH_SIM
        CInterrupt  _interrupt;
    #endif
        CPrimitives _primitives;
        CTransfer   _transfer;
        CLocks      _locks;
        CHeap       _heap;
    #if ( mP_SUPPORT_SELECT != 0 )
        CSelect     _select;
    #endif
        CTime       _time;
        CScaling    _scaling;
        CSizes      _sizes;
        mP::task    _runner;
};

static CBench theBench;

int main()
{
#ifndef BENCH_SIM
    board::setup( BENCH_CLOCK );
#endif

    mP::kernel::Run();
}
