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
 * F3: the primitives of FreeRTOS without contention - the counterpart of G3
 *
 *   semaphore.release_wait     xSemaphoreGive() + xSemaphoreTake(), a counting
 *                              semaphore
 *   mutex.retain_release       a mutex: xSemaphoreTake() + xSemaphoreGive()
 *   mutexslim.retain_release   a recursive mutex: xSemaphoreTakeRecursive() +
 *                              xSemaphoreGiveRecursive(). it has a timeout as
 *                              mutexslim, but priority inheritance as well
 *   flags.set_wait_reset       an event group: xEventGroupSetBits(),
 *                              xEventGroupWaitBits(), xEventGroupClearBits()
 *   signal.self_await          xTaskNotify( eSetBits ) to the own task and
 *                              xTaskNotifyWait()
 *   notify.self_clear          xTaskNotifyGive() to the own task and
 *                              ulTaskNotifyTake() without waiting
 *
 * no counterpart: lock, rdwrlock, event (reset by the waiter), integral,
 * countdown
 *
 ******************************************************************************/
#ifndef __BENCH_F3_PRIMITIVES_HPP__
#define __BENCH_F3_PRIMITIVES_HPP__

#include "measure.hpp"
#include "rtos.hpp"

class CPrimitives
{
    public:
        void Initialize()
        {
            _semaphore = xSemaphoreCreateCounting( 0xFFFFFFFFu, 0 );
            _mutex     = xSemaphoreCreateMutex();
            _recursive = xSemaphoreCreateRecursiveMutex();
            _flags     = xEventGroupCreate();
        }

        void Run()
        {
            bench::sample s[6];
            TaskHandle_t  self = xTaskGetCurrentTaskHandle();

            bench::time( s[0], [this] { xSemaphoreGive( _semaphore ); xSemaphoreTake( _semaphore, 0 ); } );
            bench::time( s[1], [this] { xSemaphoreTake( _mutex, portMAX_DELAY ); xSemaphoreGive( _mutex ); } );
            bench::time( s[2], [this] { xSemaphoreTakeRecursive( _recursive, 0 ); xSemaphoreGiveRecursive( _recursive ); } );
            bench::time( s[3], [this] { xEventGroupSetBits( _flags, 1 ); xEventGroupWaitBits( _flags, 1, pdFALSE, pdTRUE, 0 ); xEventGroupClearBits( _flags, 1 ); } );
            bench::time( s[4], [self] { xTaskNotify( self, 1u, eSetBits ); xTaskNotifyWait( 0, 1u, nullptr, 0 ); } );
            bench::time( s[5], [self] { xTaskNotifyGive( self ); ulTaskNotifyTake( pdFALSE, 0 ); } );

            bench::report( "semaphore.release_wait",   s[0] );
            bench::report( "mutex.retain_release",     s[1] );
            bench::report( "mutexslim.retain_release", s[2] );
            bench::report( "flags.set_wait_reset",     s[3] );
            bench::report( "signal.self_await",        s[4] );
            bench::report( "notify.self_clear",        s[5] );
        }

    private:
        SemaphoreHandle_t  _semaphore = nullptr;
        SemaphoreHandle_t  _mutex     = nullptr;
        SemaphoreHandle_t  _recursive = nullptr;
        EventGroupHandle_t _flags     = nullptr;
};

#endif
