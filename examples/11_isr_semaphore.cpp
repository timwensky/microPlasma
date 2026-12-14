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
 * EXAMPLE 11: an interrupt hands its events to a task
 *******************************************************************************
 *
 * a driver for an event source - EXTI0 here. the class owns what its
 * interrupt feeds and the task that handles it: the interrupt counts an event,
 * releases a semaphore the task waits on and sends the number of the event
 * through a queue.
 *
 * what it shows:
 *   - in an interrupt only the ...FromISR functions are allowed; they never
 *     wait. SendFromISR() into a full queue returns TIMEOUT: the item is
 *     dropped, the interrupt goes on
 *   - RegisterIRQn(): an object used by an interrupt names it. its critical
 *     section then disables exactly that interrupt in the NVIC, instead of
 *     raising BASEPRI over all of them (user manual, §3.4)
 *   - register before the object is used - here in the constructor of the
 *     driver, which runs before main() - and enable the interrupt after
 *   - the handler is an extern "C" function: it calls into the driver
 *
 * in the simulator, sim.mac raises EXTI0 every 30 000 cycles while it is
 * enabled in the NVIC. on hardware, the EXTI line of a pin would.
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

class CEventSource
{
    public:
        static constexpr uint32_t PRIORITY     = 12;
        static constexpr uint32_t IRQ_PRIORITY = 10;

    public:
        CEventSource():
            _numbers( 2 ),
            _task( [this]( mP::task *, void * ) { handle(); }, PRIORITY, example::STACK )
        {
            _instance_p = this;

            /*
             * the interrupt uses both objects through FromISR functions:
             * registered before their first use
             */
            _events.RegisterIRQn( EXTI0_IRQn );
            _numbers.RegisterIRQn( EXTI0_IRQn );
        }

        static void OnInterrupt()
        {
            _instance_p->interrupt();
        }

    private:
        void interrupt()
        {
            uint32_t number = ++_raised;

            _events.ReleaseFromISR();

            if( _numbers.SendFromISR( number ) != mT::result::OK )
            {
                ++_dropped;             // the queue was full: never wait in an ISR
            }
        }

        void handle()
        {
            uint32_t number = 0;

            NVIC_SetPriority( EXTI0_IRQn, IRQ_PRIORITY );
            NVIC_EnableIRQ( EXTI0_IRQn );       // from here on the interrupt comes

            for( uint32_t i = 1; i <= 3; ++i )
            {
                /*
                 * Wait( false, 100 ): take a count, wait at most 100 ticks -
                 * Wait( 100 ) waits the same way. Wait( true, ... ) only looks
                 */
                if( ( _events.Wait( false, 100 ) != mT::result::OK ) ||
                    ( _numbers.Receive( number, mT::timeout::NONE ) != mT::result::OK ) ||
                    ( number != i ) )
                {
                    break;
                }
            }

            expect( number == 3, "three events arrived, each with its number, in order" );

            /*
             * now the task does not take the numbers for a while: the queue holds
             * two, every further one is dropped by the interrupt
             */
            mP::task::Delay( 30 );

            expect( _dropped > 0,            "with the queue full, SendFromISR() returned TIMEOUT and the interrupt dropped the number" );
            expect( _events.GetCount() > 0,  "the semaphore counted every event meanwhile" );
            expect( _numbers.IsFull(),       "the queue holds the two numbers that fitted" );

            NVIC_DisableIRQ( EXTI0_IRQn );

            finish();
        }

    private:
        static inline CEventSource *_instance_p = nullptr;

        volatile uint32_t   _raised  = 0;
        volatile uint32_t   _dropped = 0;
        mP::semaphore       _events;
        mP::queue<uint32_t> _numbers;
        mP::task            _task;
};

CEventSource source;

extern "C" void EXTI0_IRQHandler( void )
{
    CEventSource::OnInterrupt();
}

int main()
{
    mP::kernel::Run();
}
