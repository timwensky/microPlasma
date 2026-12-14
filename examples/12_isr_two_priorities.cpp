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
 * EXAMPLE 12: one object, two interrupts of different priority
 *******************************************************************************
 *
 * a collector: two interrupts feed one queue, EXTI0 at priority 12 and EXTI1
 * at the more urgent priority 10. the class owns the queue, the task that
 * empties it and what the handlers count.
 *
 * what it shows:
 *   - with interrupts of more than one priority on one object, disabling them
 *     in the NVIC is not enough: the more urgent one could interrupt the less
 *     urgent one in the middle of an operation on the queue. EnableCoreLock()
 *     raises the lock of the object to mP_NVIC_HIGHEST_PRIORITY (user manual,
 *     §3.4)
 *   - EnterCriticalSection() / LeaveCriticalSection(): the critical section
 *     of an object, by hand - here to keep two counters together, and to read
 *     them as one consistent pair
 *
 * what to watch:
 *   - with mP_NVIC_MAX_IxER 0 every interrupt of one object must lie in the
 *     same group of 32 - IRQn 6 and 7 do
 *
 * in the simulator, sim.mac raises EXTI0 every 30 000 and EXTI1 every 70 000
 * cycles while they are enabled in the NVIC.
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

class CCollector
{
    public:
        static constexpr uint32_t PRIORITY = 12;

    public:
        CCollector():
            _sources( 32 ),
            _task( [this]( mP::task *, void * ) { collect(); }, PRIORITY, example::STACK )
        {
            _instance_p = this;

            _sources.EnableCoreLock();
            _sources.RegisterIRQn( EXTI0_IRQn, EXTI1_IRQn );
        }

        static void OnA() { _instance_p->report( 'a' ); }
        static void OnB() { _instance_p->report( 'b' ); }

    private:
        void report( char source )
        {
            uint32_t handle = _sources.EnterCriticalSection();
            {
                ++_events;
                ++_eventsCopy;
            }
            _sources.LeaveCriticalSection( handle );

            _sources.SendFromISR( source );
        }

        void collect()
        {
            uint32_t fromA  = 0;
            uint32_t fromB  = 0;
            char     source = 0;

            NVIC_SetPriority( EXTI0_IRQn, 12 );
            NVIC_SetPriority( EXTI1_IRQn, 10 );
            NVIC_EnableIRQ( EXTI0_IRQn );
            NVIC_EnableIRQ( EXTI1_IRQn );

            for( uint32_t i = 0; i < 20; ++i )
            {
                if( _sources.Receive( source, 100 ) != mT::result::OK )
                {
                    break;
                }

                ( source == 'a' ) ? ++fromA : ++fromB;
            }

            NVIC_DisableIRQ( EXTI0_IRQn );
            NVIC_DisableIRQ( EXTI1_IRQn );

            std::printf( "from EXTI0 %u, from EXTI1 %u\n", (unsigned) fromA, (unsigned) fromB );
            expect( fromA + fromB == 20,            "twenty items arrived" );
            expect( ( fromA > 0 ) && ( fromB > 0 ), "from both interrupts" );
            expect( fromA > fromB,                  "more from EXTI0, which comes more often" );

            uint32_t handle = _sources.EnterCriticalSection();
            uint32_t a      = _events;
            uint32_t b      = _eventsCopy;
            _sources.LeaveCriticalSection( handle );

            expect( a == b, "inside the critical section the pair is read as one" );

            finish();
        }

    private:
        static inline CCollector *_instance_p = nullptr;

        volatile uint32_t _events     = 0;
        volatile uint32_t _eventsCopy = 0;
        mP::queue<char>   _sources;
        mP::task          _task;
};

CCollector collector;

extern "C" void EXTI0_IRQHandler( void ) { CCollector::OnA(); }
extern "C" void EXTI1_IRQHandler( void ) { CCollector::OnB(); }

int main()
{
    mP::kernel::Run();
}
