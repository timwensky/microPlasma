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
 * G2: interrupts
 *
 *   irq.entry              EXTI0, raised by software through NVIC->STIR: from
 *                          before the write to the first line of the handler.
 *                          a bare handler, no kernel involved
 *   irq.to_task            the handler releases a semaphore, a task waits on
 *                          it: from before the write to the first line of the
 *                          task behind Wait()
 *   irq.above_barrier      TIM7 every 1 201 cycles at priority 2, more urgent
 *                          than mP_NVIC_HIGHEST_PRIORITY: its latency, read
 *                          from TIM7->CNT at the start of the handler, over
 *                          100 000 interrupts while two tasks keep the kernel
 *                          busy. no lock of the kernel can hold it back - the
 *                          maximum shows it
 *   irq.below_barrier      the same at priority 13, mP_NVIC_LOWEST_PRIORITY,
 *                          the least urgent an interrupt of the application
 *                          should have: the core lock of the kernel holds it
 *                          back, the lock of an object it does not use does
 *                          not. the maximum is the longest lock that met it
 *
 * 1 201 cycles do not divide the tick: the interrupts meet every phase of it,
 * and with it whatever the kernel does once per tick
 *
 * TIM7 counts with the clock of the core (APB1 undivided, no prescaler): its
 * count at the start of the handler is the latency in cycles. on hardware
 * only - the simulator raises neither EXTI0 through STIR nor TIM7.
 *
 ******************************************************************************/
#ifndef __BENCH_G2_INTERRUPT_HPP__
#define __BENCH_G2_INTERRUPT_HPP__

#include "measure.hpp"

class CInterrupt
{
    public:
        static constexpr uint32_t WOKEN    = 4;     // the task the handler wakes
        static constexpr uint32_t LOAD     = 31;    // the two tasks that keep the kernel busy: less
                                                    // urgent than the caller, which has to get on
        static constexpr size_t   STACK    = 256;
        static constexpr uint32_t PERIOD   = 1201;      // cycles between two TIM7 interrupts: no divisor of the tick
        static constexpr uint32_t TICKS    = 100000;    // TIM7 interrupts per measurement: a second, a thousand ticks

        /*
         * the tasks end with this group: SHORT_LIVED puts their control blocks
         * and stacks at the dynamic end of the heap, so nothing they give back
         * lies in front of the large free block (see G10)
         */
        static constexpr mT::create CREATE = mT::create::TASK_SUSPENDED | mT::create::SHORT_LIVED;

    public:
        CInterrupt():
            _woken( [this]( mP::task *, void * ) { woken();  }, WOKEN,    STACK, CREATE ),
            _sender( [this]( mP::task *, void * ) { send();   }, LOAD,     STACK, CREATE ),
            _taker ( [this]( mP::task *, void * ) { take();   }, LOAD,     STACK, CREATE )
        {
            _instance_p = this;
            _semaphore.RegisterIRQn( EXTI0_IRQn );      // the handler releases it: register before use
        }

        void Run()
        {
            NVIC_SetPriority( EXTI0_IRQn, 10 );
            NVIC_EnableIRQ( EXTI0_IRQn );

            /*
             * a bare handler
             */
            _mode = BARE;

            for( uint32_t i = 0; i < bench::RUNS; ++i )
            {
                uint32_t t0 = bench::cycles();
                NVIC->STIR = EXTI0_IRQn;
                __DSB();
                __ISB();
                _entry.add( _isr - t0 );
            }

            /*
             * from the handler into a task
             */
            _mode = WAKE;
            _woken.Resume();                            // more urgent: runs at once and waits

            for( uint32_t i = 0; i < bench::RUNS; ++i )
            {
                _stamp = bench::cycles();
                NVIC->STIR = EXTI0_IRQn;
                __DSB();
                __ISB();
            }

            _woken.Wait();
            NVIC_DisableIRQ( EXTI0_IRQn );

            /*
             * TIM7 above and below the barrier, the kernel under load
             */
            _sender.Resume();
            _taker.Resume();
            timer( 2,  _above );
            timer( 13, _below );
            _stop = true;
            _sender.Wait();
            _taker.Wait();

            bench::report( "irq.entry",         _entry );
            bench::report( "irq.to_task",       _toTask );
            bench::report( "irq.above_barrier", _above );
            bench::report( "irq.below_barrier", _below );
        }

        static void OnExti0()
        {
            _instance_p->exti0();
        }

        static void OnTim7()
        {
            _instance_p->tim7();
        }

    private:
        enum mode_t { BARE, WAKE };

        void exti0()
        {
            if( _mode == BARE )
            {
                _isr = bench::cycles();
            }
            else
            {
                _semaphore.ReleaseFromISR();
            }
        }

        void woken()
        {
            for( uint32_t i = 0; i < bench::RUNS; ++i )
            {
                _semaphore.Wait( false, mT::timeout::INFINITE );
                _toTask.add( bench::cycles() - _stamp );
            }
        }

        /*
         * TIM7 at the given priority for TICKS interrupts
         */
        void timer( uint32_t priority, bench::sample& into )
        {
            _into_p = &into;
            _count  = 0;

            RCC->APB1ENR1 |= RCC_APB1ENR1_TIM7EN;
            (void) RCC->APB1ENR1;

            TIM7->CR1  = 0;
            TIM7->PSC  = 0;
            TIM7->ARR  = PERIOD - 1;
            TIM7->CNT  = 0;
            TIM7->SR   = 0;
            TIM7->DIER = TIM_DIER_UIE;

            NVIC_SetPriority( TIM7_IRQn, priority );
            NVIC_ClearPendingIRQ( TIM7_IRQn );
            NVIC_EnableIRQ( TIM7_IRQn );

            TIM7->CR1 = TIM_CR1_CEN;

            while( _count < TICKS )
            {
                mP::task::Delay( 1 );
            }

            TIM7->CR1 = 0;
            NVIC_DisableIRQ( TIM7_IRQn );
        }

        /*
         * the handler of TIM7: it must call nothing of the kernel - above the
         * barrier no lock of the kernel protects anything
         */
        void tim7()
        {
            uint32_t latency = TIM7->CNT;

            TIM7->SR = 0;

            if( _count < TICKS )
            {
                _into_p->add( latency + bench::overhead() );    // add() takes the overhead off again
                ++_count;
            }
        }

        void send()
        {
            while( !_stop )
            {
                _load.Send( 1u, 1 );
            }
        }

        void take()
        {
            uint32_t value;

            while( !_stop )
            {
                _load.Receive( value, 1 );
            }
        }

    private:
        static inline CInterrupt *_instance_p = nullptr;

        volatile mode_t    _mode  = BARE;
        volatile uint32_t  _isr   = 0;
        volatile uint32_t  _stamp = 0;
        volatile uint32_t  _count = 0;
        volatile bool      _stop  = false;
        bench::sample     *_into_p = nullptr;

        bench::sample      _entry;
        bench::sample      _toTask;
        bench::sample      _above;
        bench::sample      _below;

        mP::semaphore      _semaphore;
        mP::queue<uint32_t> _load { 4 };

        mP::task           _woken;
        mP::task           _sender;
        mP::task           _taker;
};

extern "C" void EXTI0_IRQHandler( void )
{
    CInterrupt::OnExti0();
}

extern "C" void TIM7_IRQHandler( void )
{
    CInterrupt::OnTim7();
}

#endif
