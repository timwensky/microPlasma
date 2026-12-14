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
 * what the FreeRTOS side of the measurements shares
 *
 *   rtos::priority( p )   the priority of FreeRTOS for priority p of
 *                         microPlasma: microPlasma counts 0 as the most
 *                         urgent, FreeRTOS 31. so every measurement keeps
 *                         who is more urgent than whom
 *   rtos::task            a task whose body is a member function, ended by
 *                         returning from it, and that can be waited for -
 *                         what a task of microPlasma brings, here built from
 *                         a static bridge, a semaphore and vTaskDelete()
 *
 * the measurements themselves call FreeRTOS directly; rtos::task is only the
 * frame around them and is outside every measurement
 *
 ******************************************************************************/
#ifndef __BENCH_RTOS_HPP__
#define __BENCH_RTOS_HPP__

#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include "queue.h"
#include "event_groups.h"
#include "timers.h"

namespace rtos
{

constexpr UBaseType_t priority( uint32_t p )
{
    return( (UBaseType_t) ( 31u - p ) );
}

class task
{
    public:
        /*
         * creates the task with the member function F of object as its body;
         * suspended, it waits for Resume()
         */
        template<class C, void ( C::*F )()>
        void Create( C *object, uint32_t priority, uint32_t stack, bool suspended = true )
        {
            _object = object;
            _run    = []( void *p ) { ( static_cast<C *>( p )->*F )(); };

            if( _ended == nullptr )
            {
                _ended = xSemaphoreCreateBinary();
            }

            xTaskCreate( &task::body, "bench", stack, this, priority, &_handle );

            if( suspended )
            {
                vTaskSuspend( _handle );
            }
        }

        void Resume()
        {
            vTaskResume( _handle );
        }

        /*
         * waits until the body has returned
         */
        void Wait()
        {
            xSemaphoreTake( _ended, portMAX_DELAY );
        }

        TaskHandle_t Handle() const
        {
            return( _handle );
        }

    private:
        static void body( void *p )
        {
            task *self = static_cast<task *>( p );

            self->_run( self->_object );
            xSemaphoreGive( self->_ended );
            vTaskDelete( nullptr );
        }

    private:
        void              *_object = nullptr;
        void            ( *_run )( void * ) = nullptr;
        SemaphoreHandle_t  _ended  = nullptr;
        TaskHandle_t       _handle = nullptr;
};

}   // namespace rtos

#endif
