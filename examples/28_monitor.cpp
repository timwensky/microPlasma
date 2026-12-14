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
 * EXAMPLE 28: noticing a task that hangs
 *******************************************************************************
 *
 * a watchdog asks at regular intervals whether every monitored task has
 * reported since the last time. one of the workers stops reporting.
 *
 * what it shows:
 *   - MonitorSelf() switches the monitoring of the calling task on, Alive()
 *     reports for the running round
 *   - AllAlive(): true when every monitored task has reported - then the next
 *     round begins. one task asks, and only one
 *   - Missing(), with mP_ENABLE_MONITOR_ANALYSIS, names who did not report -
 *     here asked through the class that owns the task
 *
 * what to watch:
 *   - a task reports in a loop whose wait may last as long as it likes, never
 *     where a wait has to end within the deadline: a wait with a timeout
 *     returns regularly even when what it waits for never comes
 *   - the kernel only counts. the deadline and the reaction belong to the
 *     watchdog - here three missed rounds in a row
 *
 * the tasks are made in the constructors of global objects: microPlasma is
 * up before main(), and no task runs before mP::kernel::Run() (example 02,
 * user manual §3.10)
 *
 * config: mP_SUPPORT_TASK_MONITOR=1 mP_ENABLE_MONITOR_ANALYSIS=1
 *
 ******************************************************************************/
#include "microPlasma.hpp"
#include "example.hpp"

using namespace microPlasma;

/*
 * reports every 5 ticks - and, given a number of rounds, hangs after them
 */
class CWorker
{
    public:
        static constexpr uint32_t FOREVER = UINT32_MAX;

    public:
        CWorker( uint32_t priority, uint32_t rounds = FOREVER ):
            _rounds( rounds ),
            _task( [this]( mP::task *, void * ) { work(); }, priority, example::STACK )
        {
        }

        bool Hangs() { return( _task.Missing() ); }

    private:
        void work()
        {
            mP::task::MonitorSelf();

            for( uint32_t round = 0; round < _rounds; ++round )
            {
                mP::task::Alive();
                mP::task::Delay( 5 );
            }

            _never.Wait();              // hangs here for good
        }

    private:
        const uint32_t _rounds;
        mP::event      _never;          // nobody ever sets it
        mP::task       _task;
};

class CWatchdog
{
    public:
        static constexpr uint32_t PRIORITY = 5;
        static constexpr uint32_t INTERVAL = 10;
        static constexpr uint32_t LIMIT    = 3;     // missed rounds in a row

    public:
        CWatchdog( CWorker& steady, CWorker& stuck ):
            _steady( steady ),
            _stuck ( stuck ),
            _task( [this]( mP::task *, void * ) { watch(); }, PRIORITY, example::STACK )
        {
        }

    private:
        void watch()
        {
            uint32_t good   = 0;
            uint32_t missed = 0;

            for( uint32_t check = 0; ( check < 20 ) && ( missed < LIMIT ); ++check )
            {
                mP::task::Delay( INTERVAL );

                if( mP::task::AllAlive() )
                {
                    ++good;
                    missed = 0;
                }
                else
                {
                    ++missed;
                }
            }

            expect( good > 0,          "while both reported, the rounds closed" );
            expect( missed == LIMIT,   "then three rounds in a row stayed open: a task hangs" );
            expect( _stuck.Hangs(),    "Missing() names the task that hangs" );
            expect( !_steady.Hangs(),  "and not the one that reports" );

            finish();
        }

    private:
        CWorker& _steady;
        CWorker& _stuck;
        mP::task _task;
};

CWorker   steady( 10 );
CWorker   stuck( 11, 4 );
CWatchdog watchdog( steady, stuck );

int main()
{
    mP::kernel::Run();
}
