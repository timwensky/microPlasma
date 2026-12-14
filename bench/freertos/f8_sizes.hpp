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
 * F8: sizes in FreeRTOS - the counterpart of G8, in bytes, for the
 * configuration of this run. the control block of each kind is the size of
 * its Static..._t type, which FreeRTOS keeps as large as the real one. a
 * handle is one pointer. a task adds its stack; a queue the room for its
 * items. the code size of a minimal program comes from run.sh, out of the map
 * of freertos/minimal.cpp
 *
 * no counterpart: lock, rdwrlock, event, integral, countdown, stack,
 * dynqueue, list, mempool
 *
 ******************************************************************************/
#ifndef __BENCH_F8_SIZES_HPP__
#define __BENCH_F8_SIZES_HPP__

#include "measure.hpp"
#include "rtos.hpp"

class CSizes
{
    public:
        void Run()
        {
            bench::value( "size.handle",           sizeof( SemaphoreHandle_t ),            "bytes" );
            bench::value( "size.task",             sizeof( StaticTask_t ),                 "bytes" );
            bench::value( "size.task_stack_min",   configMINIMAL_STACK_SIZE * 4,           "bytes" );
            bench::value( "size.timer",            sizeof( StaticTimer_t ),                "bytes" );
            bench::value( "size.semaphore",        sizeof( StaticSemaphore_t ),            "bytes" );
            bench::value( "size.mutex",            sizeof( StaticSemaphore_t ),            "bytes" );
            bench::value( "size.mutexslim",        sizeof( StaticSemaphore_t ),            "bytes" );
            bench::value( "size.flags",            sizeof( StaticEventGroup_t ),           "bytes" );
            bench::value( "size.queue",            sizeof( StaticQueue_t ),                "bytes" );
            bench::value( "size.mailbox",          sizeof( StaticQueue_t ),                "bytes" );
        }
};

#endif
