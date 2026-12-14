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
 * F6: time in FreeRTOS - the counterpart of G6
 *
 * in the image BENCH_TICK, where the SysTick handler of FreeRTOS is called
 * through one that times it:
 *   tick.<n>_waiting       one call of the SysTick handler of FreeRTOS while
 *                          n tasks wait with a long timeout, n = 0, 1, 8, 32.
 *                          FreeRTOS has no call to count a tick from outside,
 *                          as ExecuteTick() of microPlasma; the handler does
 *                          the same work: mask, count, look for tasks due,
 *                          ask for a switch
 *
 * in the base image:
 *   time.delayuntil        the time between two wake-ups of
 *                          xTaskDelayUntil( 1 )
 *   time.timer             the same between two callbacks of a software
 *                          timer with a period of one tick. the callback runs
 *                          in the timer task of FreeRTOS, at the priority of
 *                          the timer of G6
 *
 ******************************************************************************/
#ifndef __BENCH_F6_TIME_HPP__
#define __BENCH_F6_TIME_HPP__

#include "measure.hpp"
#include "rtos.hpp"

#ifdef BENCH_TICK
extern "C" void xPortSysTickHandler( void );        // port.c of FreeRTOS
#endif

class CTime
{
    public:
        static constexpr uint32_t PERIODIC = 3;     // priorities of microPlasma, as in G6
        static constexpr uint32_t SLEEPER  = 20;
        static constexpr uint32_t STACK    = 256;

    public:
        void Initialize()
        {
            _instance_p = this;

        #ifndef BENCH_TICK
            _periodic.Create<CTime, &CTime::periodic>( this, rtos::priority( PERIODIC ), STACK );
            _timer = xTimerCreate( "bench", 1, pdTRUE, this, &CTime::onTimer );
        #endif
        }

    #ifdef BENCH_TICK
        void RunTick()
        {
            const uint32_t counts[] = { 0, 1, 8, 32 };
            const char    *names[]  = { "tick.0_waiting", "tick.1_waiting", "tick.8_waiting", "tick.32_waiting" };
            TaskHandle_t   sleepers[32];
            uint32_t       made = 0;

            for( uint32_t k = 0; k < 4; ++k )
            {
                while( made < counts[k] )
                {
                    xTaskCreate( []( void * ) { vTaskDelay( 1000000000u ); vTaskSuspend( nullptr ); },
                                 "sleeper", configMINIMAL_STACK_SIZE, nullptr, rtos::priority( SLEEPER ), &sleepers[made++] );
                }

                bench::sample s;

                /*
                 * the caller only spins while the ticks are timed: it is the
                 * one ready task, nothing is due, no tick asks for a switch
                 */
                _tick_p = &s;

                while( s.n() < bench::RUNS )
                {
                    __COMPILER_BARRIER();       // the handler adds to s: read it anew
                }

                _tick_p = nullptr;

                bench::report( names[k], s );
            }

            for( uint32_t i = 0; i < made; ++i )
            {
                vTaskDelete( sleepers[i] );
            }
        }

        /*
         * the SysTick handler of this image
         */
        static void OnTick()
        {
            bench::sample *s_p = _instance_p->_tick_p;

            if( s_p == nullptr )
            {
                xPortSysTickHandler();
            }
            else
            {
                uint32_t t0 = bench::cycles();
                xPortSysTickHandler();
                s_p->add( bench::cycles() - t0 );
            }
        }
    #else
        void Run()
        {
            _periodic.Resume();
            _periodic.Wait();

            xTimerStart( _timer, 0 );

            while( xTimerIsTimerActive( _timer ) != pdFALSE )
            {
                vTaskDelay( 10 );
            }

            bench::report( "time.delayuntil", _delayUntil );
            bench::report( "time.timer",      _timerInterval );
        }
    #endif

    private:
        void periodic()
        {
            TickType_t waketime = xTaskGetTickCount();
            uint32_t   last     = 0;

            for( uint32_t i = 0; i <= bench::RUNS; ++i )
            {
                xTaskDelayUntil( &waketime, 1 );

                uint32_t now = bench::cycles();

                if( i != 0 )
                {
                    _delayUntil.add( now - last + bench::overhead() );
                }

                last = now;
            }
        }

        static void onTimer( TimerHandle_t timer )
        {
            static_cast<CTime *>( pvTimerGetTimerID( timer ) )->timer( timer );
        }

        void timer( TimerHandle_t timer )
        {
            uint32_t now = bench::cycles();

            if( _timerCalls != 0 )
            {
                _timerInterval.add( now - _timerLast + bench::overhead() );
            }

            _timerLast = now;

            if( ++_timerCalls > bench::RUNS )
            {
                xTimerStop( timer, 0 );
            }
        }

    private:
        static inline CTime *_instance_p = nullptr;

        bench::sample * volatile _tick_p = nullptr;
        bench::sample  _delayUntil;
        bench::sample  _timerInterval;
        uint32_t       _timerLast  = 0;
        uint32_t       _timerCalls = 0;

        rtos::task     _periodic;
        TimerHandle_t  _timer = nullptr;
};

#ifdef BENCH_TICK
extern "C" void SysTick_Handler( void )
{
    CTime::OnTick();
}
#endif

#endif
