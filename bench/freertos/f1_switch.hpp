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
 * F1: what a task switch costs in FreeRTOS - the counterpart of G1
 *
 *   switch.yield           taskYIELD() between two tasks of one priority
 *   switch.yield_alone     taskYIELD() with no other ready task of the
 *                          same priority
 *   switch.semaphore       xSemaphoreGive() wakes a more urgent task in
 *                          xSemaphoreTake(), a counting semaphore
 *   switch.semaphore_fpu   the same, both tasks use the FPU
 *   switch.signal          xTaskNotify( eSetBits ) wakes xTaskNotifyWait():
 *                          the bits of the notification are the signals
 *   switch.notify          xTaskNotifyGive() wakes ulTaskNotifyTake()
 *   switch.queue           xQueueSend() wakes xQueueReceive()
 *   switch.mailbox         a queue of length 1: xQueueOverwrite() wakes
 *                          xQueueReceive()
 *   switch.flags           an event group: xEventGroupSetBits() wakes
 *                          xEventGroupWaitBits(); the woken task clears the
 *                          bit after the measurement
 *   cycle.<primitive>      the whole round of each of the above
 *   ready.<primitive>      the same wakes of a less urgent task
 *
 * measured as in G1, see there. no counterpart: stack, dynqueue
 *
 ******************************************************************************/
#ifndef __BENCH_F1_SWITCH_HPP__
#define __BENCH_F1_SWITCH_HPP__

#include "measure.hpp"
#include "rtos.hpp"

class CSwitch
{
    public:
        static constexpr uint32_t PAIR  = 10;       // priorities of microPlasma, as in G1
        static constexpr uint32_t HIGH  = 5;
        static constexpr uint32_t LOW   = 6;
        static constexpr uint32_t LAZY  = 7;        // waits, less urgent than the task that wakes it
        static constexpr uint32_t STACK = 256;

    public:
        void Initialize()
        {
            _semaphore = xSemaphoreCreateCounting( 0xFFFFFFFFu, 0 );
            _start     = xSemaphoreCreateCounting( 2, 0 );
            _queue     = xQueueCreate( 8, sizeof( uint32_t ) );
            _mailbox   = xQueueCreate( 1, sizeof( uint32_t ) );
            _flags     = xEventGroupCreate();

            _ping   .Create<CSwitch, &CSwitch::ping>   ( this, rtos::priority( PAIR ), STACK );
            _pong   .Create<CSwitch, &CSwitch::pong>   ( this, rtos::priority( PAIR ), STACK );
            _waiting.Create<CSwitch, &CSwitch::waiting>( this, rtos::priority( HIGH ), STACK );
            _waking .Create<CSwitch, &CSwitch::waking> ( this, rtos::priority( LOW ),  STACK );
            _lazy   .Create<CSwitch, &CSwitch::lazy>   ( this, rtos::priority( LAZY ), STACK );
            _eager  .Create<CSwitch, &CSwitch::eager>  ( this, rtos::priority( LOW ),  STACK );
        }

        void Run()
        {
            bench::time( _alone, [] { taskYIELD(); } );         // the caller is alone at its priority

            _ping.Resume();                 // more urgent than the caller: both run at once
            _pong.Resume();                 // and wait at _start

            vTaskSuspendAll();              // both ready in one step, as Release( 2 ) in G1:
            xSemaphoreGive( _start );       // given one by one, ping would yield to nobody
            xSemaphoreGive( _start );       // before pong is ready
            xTaskResumeAll();

            _ping.Wait();
            _pong.Wait();

            _waiting.Resume();              // more urgent than the caller: runs at once and waits
            _waking.Resume();
            _waiting.Wait();
            _waking.Wait();

            _lazy.Resume();                 // more urgent than the caller: runs at once and waits
            _eager.Resume();
            _lazy.Wait();
            _eager.Wait();

            bench::report( "switch.yield",         _yield );
            bench::report( "switch.yield_alone",   _alone );
            bench::report( "switch.semaphore",     _result[SEMAPHORE] );
            bench::report( "switch.semaphore_fpu", _result[SEMAPHORE_FPU] );
            bench::report( "switch.signal",        _result[SIGNAL] );
            bench::report( "switch.notify",        _result[NOTIFY] );
            bench::report( "switch.queue",         _result[QUEUE] );
            bench::report( "switch.mailbox",       _result[MAILBOX] );
            bench::report( "switch.flags",         _result[FLAGS] );
            bench::report( "cycle.semaphore",      _cycle[SEMAPHORE] );
            bench::report( "cycle.semaphore_fpu",  _cycle[SEMAPHORE_FPU] );
            bench::report( "cycle.signal",         _cycle[SIGNAL] );
            bench::report( "cycle.notify",         _cycle[NOTIFY] );
            bench::report( "cycle.queue",          _cycle[QUEUE] );
            bench::report( "cycle.mailbox",        _cycle[MAILBOX] );
            bench::report( "cycle.flags",          _cycle[FLAGS] );
            bench::report( "ready.semaphore",      _ready[SEMAPHORE] );
            bench::report( "ready.signal",         _ready[SIGNAL] );
            bench::report( "ready.notify",         _ready[NOTIFY] );
            bench::report( "ready.queue",          _ready[QUEUE] );
            bench::report( "ready.mailbox",        _ready[MAILBOX] );
            bench::report( "ready.flags",          _ready[FLAGS] );
        }

    private:
        enum mode_t { SEMAPHORE, SIGNAL, NOTIFY, QUEUE, MAILBOX, FLAGS, SEMAPHORE_FPU, MODES };     // the FPU last, as in G1

        void ping()
        {
            xSemaphoreTake( _start, portMAX_DELAY );

            for( uint32_t i = 0; i < bench::RUNS; ++i )
            {
                uint32_t t0 = bench::cycles();
                taskYIELD();
                _yield.add( ( bench::cycles() - t0 + bench::overhead() ) / 2 );
            }

            _done = true;
        }

        void pong()
        {
            xSemaphoreTake( _start, portMAX_DELAY );

            while( !_done )
            {
                taskYIELD();
            }
        }

        void waiting()
        {
            for( uint32_t mode = 0; mode < MODES; ++mode )
            {
                for( uint32_t i = 0; i < bench::RUNS; ++i )
                {
                    switch( mode )
                    {
                        case SEMAPHORE:
                            xSemaphoreTake( _semaphore, portMAX_DELAY );
                            break;

                        case SEMAPHORE_FPU:
                            xSemaphoreTake( _semaphore, portMAX_DELAY );
                            bench::fpu( _f );       // this task uses the FPU
                            break;

                        case SIGNAL:
                            xTaskNotifyWait( 0, 1u, nullptr, portMAX_DELAY );
                            break;

                        case NOTIFY:
                            ulTaskNotifyTake( pdFALSE, portMAX_DELAY );
                            break;

                        case QUEUE:
                            xQueueReceive( _queue, &_value, portMAX_DELAY );
                            break;

                        case MAILBOX:
                            xQueueReceive( _mailbox, &_value, portMAX_DELAY );
                            break;

                        case FLAGS:
                            xEventGroupWaitBits( _flags, 1, pdFALSE, pdTRUE, portMAX_DELAY );
                            break;
                    }

                    uint32_t then = _stamp;

                    _result[mode].add( bench::cycles() - then );

                    if( mode == FLAGS )
                    {
                        xEventGroupClearBits( _flags, 1 );     // the next set changes them again
                    }

                }
            }
        }

        void waking()
        {
            TaskHandle_t waiting = _waiting.Handle();
            uint32_t     one     = 1;

            for( uint32_t mode = 0; mode < MODES; ++mode )
            {
                for( uint32_t i = 0; i < bench::RUNS; ++i )
                {
                    if( mode == SEMAPHORE_FPU )
                    {
                        bench::fpu( _g );           // and so does this one
                    }

                    uint32_t t0 = bench::cycles();

                    _stamp = t0;

                    switch( mode )
                    {
                        case SEMAPHORE:
                        case SEMAPHORE_FPU: xSemaphoreGive( _semaphore );             break;
                        case SIGNAL:        xTaskNotify( waiting, 1u, eSetBits );     break;
                        case NOTIFY:        xTaskNotifyGive( waiting );               break;
                        case QUEUE:         xQueueSend( _queue, &one, portMAX_DELAY ); break;
                        case MAILBOX:       xQueueOverwrite( _mailbox, &one );        break;
                        case FLAGS:         xEventGroupSetBits( _flags, 1 );          break;
                    }

                    _cycle[mode].add( bench::cycles() - t0 );     // the woken task has taken it and waits again
                }
            }
        }

        /*
         * the same waits as waiting(), in a task less urgent than the one that
         * wakes it: the wake only makes it ready, it runs while eager() sleeps
         */
        void lazy()
        {
            for( uint32_t mode = 0; mode < SEMAPHORE_FPU; ++mode )
            {
                for( uint32_t i = 0; i < bench::RUNS; ++i )
                {
                    switch( mode )
                    {
                        case SEMAPHORE: xSemaphoreTake( _semaphore, portMAX_DELAY );                  break;
                        case SIGNAL:    xTaskNotifyWait( 0, 1u, nullptr, portMAX_DELAY );             break;
                        case NOTIFY:    ulTaskNotifyTake( pdFALSE, portMAX_DELAY );                   break;
                        case QUEUE:     xQueueReceive( _queue, &_value, portMAX_DELAY );              break;
                        case MAILBOX:   xQueueReceive( _mailbox, &_value, portMAX_DELAY );            break;
                        case FLAGS:     xEventGroupWaitBits( _flags, 1, pdFALSE, pdTRUE, portMAX_DELAY );
                                        xEventGroupClearBits( _flags, 1 );                            break;
                    }

                }

            }

        }

        /*
         * wakes lazy(), which is less urgent: from before the wake to the line
         * behind it, no task switch follows. the delay of one tick lets lazy()
         * take the item and wait again before the next wake
         */
        void eager()
        {
            TaskHandle_t lazy = _lazy.Handle();
            uint32_t     one  = 1;

            for( uint32_t mode = 0; mode < SEMAPHORE_FPU; ++mode )
            {
                for( uint32_t i = 0; i < bench::RUNS; ++i )
                {
                    vTaskDelay( 1 );

                    uint32_t t0 = bench::cycles();

                    switch( mode )
                    {
                        case SEMAPHORE: xSemaphoreGive( _semaphore );              break;
                        case SIGNAL:    xTaskNotify( lazy, 1u, eSetBits );         break;
                        case NOTIFY:    xTaskNotifyGive( lazy );                   break;
                        case QUEUE:     xQueueSend( _queue, &one, portMAX_DELAY ); break;
                        case MAILBOX:   xQueueOverwrite( _mailbox, &one );         break;
                        case FLAGS:     xEventGroupSetBits( _flags, 1 );           break;
                    }

                    _ready[mode].add( bench::cycles() - t0 );
                }

            }

        }

    private:
        volatile uint32_t  _stamp = 0;
        volatile float     _f     = 1.0f;
        volatile float     _g     = 1.0f;
        volatile bool      _done  = false;
        bench::sample      _yield;
        bench::sample      _alone;
        bench::sample      _result[MODES];
        bench::sample      _cycle[MODES];
        bench::sample      _ready[MODES];
        SemaphoreHandle_t  _semaphore = nullptr;
        SemaphoreHandle_t  _start     = nullptr;
        QueueHandle_t      _queue     = nullptr;
        QueueHandle_t      _mailbox   = nullptr;
        EventGroupHandle_t _flags     = nullptr;
        uint32_t           _value     = 0;

        rtos::task         _ping;
        rtos::task         _pong;
        rtos::task         _waiting;
        rtos::task         _waking;
        rtos::task         _lazy;
        rtos::task         _eager;
};

#endif
