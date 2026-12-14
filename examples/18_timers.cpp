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
 * EXAMPLE 18: timers
 *******************************************************************************
 *
 * a timer is a task that calls its callback each period. so the callback may
 * wait like any task - but it must not Start(), Stop() or Dispose() its own
 * timer: it uses StopSelf() and the ...Own...() functions.
 *
 * what it shows:
 *   - a timer is created stopped; Start() starts it, the first callback comes
 *     one period later
 *   - mT::create::TIMER_ONE_SHOT: one callback per Start()
 *   - Start( mP::timer::START_EXPIRED ): the first callback at once
 *   - a callback that waits, and one that stops its own timer with StopSelf()
 *   - Stop() from another task
 *   - timers as members of a class, made in its constructor, the callbacks as
 *     member functions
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

class CTimers
{
    public:
        static constexpr uint32_t PRIORITY    = 10;     // of the timers' tasks
        static constexpr size_t   TIMER_STACK = 256;    // the callbacks print nothing
        static constexpr uint32_t CHECKER     = 20;

    public:
        CTimers():
            _every10   ( [this] { ++_periodic; },  PRIORITY, TIMER_STACK, 10 ),
            _once      ( [this] { ++_oneShot; },   PRIORITY, TIMER_STACK, 10, mT::create::TIMER_ONE_SHOT ),
            _atOnce    ( [this] { ++_expired; },   PRIORITY, TIMER_STACK, 50 ),
            _threeTimes( [this] { threeTimes(); }, PRIORITY, TIMER_STACK, 5 ),
            _patient   ( [this] { patient(); },    PRIORITY, TIMER_STACK, 10 ),
            _checker   ( [this]( mP::task *, void * ) { check(); }, CHECKER, example::STACK )
        {
        }

    private:
        void threeTimes()
        {
            if( ++_selfStops == 3 )
            {
                mP::timer::StopSelf();      // not Stop(): that would wait for this very callback
            }
        }

        void patient()
        {
            mP::task::Delay( 3 );           // a callback may wait: the timer is a task
            ++_waited;
        }

        void check()
        {
            mP::task::Delay( 20 );
            expect( _periodic == 0, "a timer is created stopped: nothing ran in 20 ticks" );

            _every10.Start();
            _once.Start();
            _atOnce.Start( mP::timer::START_EXPIRED );
            _threeTimes.Start();
            _patient.Start();

            expect( _expired == 1, "START_EXPIRED: the first callback came at once" );

            mP::task::Delay( 55 );

            expect( _periodic == 5,  "the periodic timer: five callbacks in 55 ticks, at 10, 20 ... 50" );
            expect( _oneShot == 1,   "the one shot timer: one callback" );
            expect( _expired == 2,   "the expired timer: at once and after its period of 50" );
            expect( _selfStops == 3, "the timer that stopped itself after three callbacks" );
            expect( !_threeTimes.IsStarted(), "it is stopped" );
            expect( _waited >= 4,    "the callback that waits 3 ticks each time still ran each period" );

            expect( _every10.Stop(), "Stop() from another task" );
            uint32_t now = _periodic;
            mP::task::Delay( 30 );
            expect( _periodic == now, "no callback after Stop()" );

            finish();
        }

    private:
        uint32_t  _periodic  = 0;
        uint32_t  _oneShot   = 0;
        uint32_t  _expired   = 0;
        uint32_t  _selfStops = 0;
        uint32_t  _waited    = 0;

        mP::timer _every10;
        mP::timer _once;
        mP::timer _atOnce;
        mP::timer _threeTimes;
        mP::timer _patient;
        mP::task  _checker;
};

CTimers timers;

int main()
{
    mP::kernel::Run();
}
