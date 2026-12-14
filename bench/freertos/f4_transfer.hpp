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
 * F4: moving data in FreeRTOS - the counterpart of G4, one item in and out
 * again, nobody waits
 *
 *   queue.u32_send_receive   xQueueSend() + xQueueReceive(), uint32_t
 *   queue.64b_send_receive   the same with a struct of 64 bytes
 *   mailbox.send_receive     a queue of length 1: xQueueOverwrite() +
 *                            xQueueReceive()
 *   heap.new_delete          32 bytes through pvPortMalloc() and vPortFree()
 *                            (heap_4)
 *
 * no counterpart: a moved std::string (a queue of FreeRTOS copies bytes),
 * stack, dynqueue, list, mempool
 *
 ******************************************************************************/
#ifndef __BENCH_F4_TRANSFER_HPP__
#define __BENCH_F4_TRANSFER_HPP__

#include "measure.hpp"
#include "rtos.hpp"

class CTransfer
{
    public:
        struct big_t
        {
            uint32_t word[16];
        };

    public:
        void Initialize()
        {
            _queueU32 = xQueueCreate( 8, sizeof( uint32_t ) );
            _queueBig = xQueueCreate( 8, sizeof( big_t ) );
            _mailbox  = xQueueCreate( 1, sizeof( uint32_t ) );
        }

        void Run()
        {
            bench::sample s[4];
            uint32_t      u = 1;
            big_t         big {};

            bench::time( s[0], [&] { xQueueSend( _queueU32, &u, 0 ); xQueueReceive( _queueU32, &u, 0 ); } );
            bench::time( s[1], [&] { xQueueSend( _queueBig, &big, 0 ); xQueueReceive( _queueBig, &big, 0 ); } );
            bench::time( s[2], [&] { xQueueOverwrite( _mailbox, &u ); xQueueReceive( _mailbox, &u, 0 ); } );
            bench::time( s[3], [&] { vPortFree( pvPortMalloc( 32 ) ); } );

            bench::report( "queue.u32_send_receive", s[0] );
            bench::report( "queue.64b_send_receive", s[1] );
            bench::report( "mailbox.send_receive",   s[2] );
            bench::report( "heap.new_delete",        s[3] );
        }

    private:
        QueueHandle_t _queueU32 = nullptr;
        QueueHandle_t _queueBig = nullptr;
        QueueHandle_t _mailbox  = nullptr;
};

#endif
