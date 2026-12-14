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
 * G8: sizes - the control block behind every handle, in bytes, for the
 * configuration of this run. a handle itself is two words: the pointer to
 * its control block and the one to its virtual functions. a task adds its
 * stack, at least mP_MINIMUM_STACK_SIZE words; the payload of a queue, stack
 * or mailbox comes on top. the code size of a minimal program comes from
 * run.sh, out of the map of minimal.cpp
 *
 ******************************************************************************/
#ifndef __BENCH_G8_SIZES_HPP__
#define __BENCH_G8_SIZES_HPP__

#include "measure.hpp"

class CSizes
{
    public:
        void Run()
        {
            bench::value( "size.handle",           sizeof( mP::semaphore ),     "bytes" );
            bench::value( "size.task",             sizeof( *_task.OCB() ),      "bytes" );
            bench::value( "size.task_stack_min",   mP_MINIMUM_STACK_SIZE * 4,   "bytes" );
            bench::value( "size.timer",            sizeof( *_timer.OCB() ),     "bytes" );
            bench::value( "size.semaphore",        sizeof( *_semaphore.OCB() ), "bytes" );
            bench::value( "size.lock",             sizeof( *_lock.OCB() ),      "bytes" );
            bench::value( "size.mutex",            sizeof( *_mutex.OCB() ),     "bytes" );
            bench::value( "size.mutexslim",        sizeof( *_mutexslim.OCB() ), "bytes" );
            bench::value( "size.rdwrlock",         sizeof( *_rdwr.OCB() ),      "bytes" );
            bench::value( "size.flags",            sizeof( *_flags.OCB() ),     "bytes" );
            bench::value( "size.event",            sizeof( *_event.OCB() ),     "bytes" );
            bench::value( "size.integral",         sizeof( *_integral.OCB() ),  "bytes" );
            bench::value( "size.countdown",        sizeof( *_countdown.OCB() ), "bytes" );
            bench::value( "size.queue",            sizeof( *_queue.OCB() ),     "bytes" );
            bench::value( "size.mailbox",          sizeof( *_mailbox.OCB() ),   "bytes" );
            bench::value( "size.stack",            sizeof( *_stack.OCB() ),     "bytes" );
            bench::value( "size.dynqueue",         sizeof( *_dynqueue.OCB() ),  "bytes" );
            bench::value( "size.list",             sizeof( *_list.OCB() ),      "bytes" );
            bench::value( "size.mempool",          sizeof( *_pool.OCB() ),      "bytes" );
        }

    private:
        mP::task                 _task;
        mP::timer                _timer;
        mP::semaphore            _semaphore;
        mP::lock                 _lock;
        mP::mutex                _mutex;
        mP::mutexslim            _mutexslim;
        mP::rdwrlock             _rdwr;
        mP::flags                _flags;
        mP::event                _event;
        mP::integral<uint32_t>   _integral;
        mP::countdown            _countdown;
        mP::queue<uint32_t>      _queue;
        mP::mailbox<uint32_t>    _mailbox;
        mP::stack<uint32_t>      _stack;
        mP::dynqueue<uint32_t>   _dynqueue;
        mP::sll::list<mP::sll::node> _list;
        mP::mempool<>            _pool;
};

#endif
