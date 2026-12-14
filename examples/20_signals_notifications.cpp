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
 * EXAMPLE 20: the signals and notifications of a task
 *******************************************************************************
 *
 * every task has 32 signals and a notification counter of its own - no
 * object needed.
 *
 * what it shows:
 *   - Signal( task, bits ) sets signals of another task; AwaitSignals( bits )
 *     waits until all of them are set, with ANY until one is; result_p says
 *     which; clearOnExit clears them
 *   - ANY_RESET waits for signals to be CLEARED - and only Signal( task, 0,
 *     mask ) resumes the waiting task, Unsignal() clears quietly
 *   - Notify() counts up; AwaitNotification() waits until the count is not 0,
 *     ClearNotification( DECREMENT ) takes one
 *
 * when to use which: signals when it matters WHICH event happened,
 * notifications when only HOW MANY.
 *
 * the tasks are members of their classes; the other parts of the program
 * wake a task through the methods of its class, which signal or notify the
 * member - _task.Signal( ... ), as in an application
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

/*
 * waits for signals
 */
class CReceiver
{
    public:
        static constexpr uint32_t PRIORITY = 10;
        static constexpr uint32_t RX       = 1u << 0;
        static constexpr uint32_t TX       = 1u << 1;
        static constexpr uint32_t BUSY     = 1u << 2;

    public:
        CReceiver():
            _task( [this]( mP::task *, void * ) { receive(); }, PRIORITY, example::STACK )
        {
        }

        void Received()        { _task.Signal( RX ); }
        void Transmitted()     { _task.Signal( TX ); }
        void Busy()            { _task.Signal( BUSY ); }
        void IdleQuietly()     { _task.Unsignal( BUSY ); }                 // clears, resumes nobody
        void Idle()            { _task.Signal( 0, BUSY ); }                // clears and resumes

        uint32_t AnyResult() const { return( _anyResult ); }
        bool     BothSeen()  const { return( _bothSeen ); }
        bool     IdleSeen()  const { return( _idleSeen ); }

    private:
        void receive()
        {
            /*
             * ANY: one of the two, result_p says which; cleared on the way out
             */
            mP::task::AwaitSignals( RX | TX, mT::await::ANY, true, &_anyResult, 100 );

            /*
             * ALL: both, cleared on the way out
             */
            _bothSeen = ( mP::task::AwaitSignals( RX | TX, true, 100u ) == mT::result::OK );

            /*
             * ANY_RESET: wait for BUSY to be cleared
             */
            _idleSeen = ( mP::task::AwaitSignals( BUSY, mT::await::ANY_RESET, 100 ) == mT::result::OK );
        }

    private:
        uint32_t _anyResult = 0;
        bool     _bothSeen  = false;
        bool     _idleSeen  = false;
        mP::task _task;
};

/*
 * counts what it is notified of
 */
class CCounter
{
    public:
        static constexpr uint32_t PRIORITY = 11;

    public:
        CCounter():
            _task( [this]( mP::task *, void * ) { count(); }, PRIORITY, example::STACK )
        {
        }

        void Event()            { _task.Notify(); }
        uint32_t Handled() const { return( _handled ); }

    private:
        void count()
        {
            while( mP::task::AwaitNotification( mT::action::NONE, 20 ) == mT::result::OK )
            {
                mP::task::ClearNotification( mT::action::DECREMENT );   // one handled
                ++_handled;
            }
        }

    private:
        uint32_t _handled = 0;
        mP::task _task;
};

class CController
{
    public:
        static constexpr uint32_t PRIORITY = 20;

    public:
        CController( CReceiver& receiver, CCounter& counter ):
            _receiver( receiver ),
            _counter ( counter ),
            _task( [this]( mP::task *, void * ) { control(); }, PRIORITY, example::STACK )
        {
        }

    private:
        void control()
        {
            _receiver.Transmitted();
            expect( _receiver.AnyResult() == CReceiver::TX, "ANY: the receiver went on with TX, result_p said so" );

            _receiver.Busy();                       // for the third wait, further down

            _receiver.Received();
            expect( !_receiver.BothSeen(), "ALL: RX alone is not enough - TX was cleared on the way out of the first wait" );
            _receiver.Transmitted();
            expect( _receiver.BothSeen(),  "with TX set again both are set" );

            _receiver.IdleQuietly();
            expect( !_receiver.IdleSeen(), "Unsignal() cleared BUSY quietly: the waiting task was not resumed" );
            _receiver.Busy();
            _receiver.Idle();
            expect( _receiver.IdleSeen(),  "Signal( 0, BUSY ) cleared it and resumed the task" );

            _counter.Event();
            _counter.Event();
            _counter.Event();
            mP::task::Delay( 1 );
            expect( _counter.Handled() == 3, "three notifications, three handled" );

            finish();
        }

    private:
        CReceiver& _receiver;
        CCounter&  _counter;
        mP::task   _task;
};

CReceiver   receiver;
CCounter    counter;
CController controller( receiver, counter );

int main()
{
    mP::kernel::Run();
}
