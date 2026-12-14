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
 * G4: moving data - one item in and out again, nobody waits
 *
 *   queue.u32_send_receive   a queue of uint32_t
 *   queue.64b_send_receive   a queue of a struct of 64 bytes
 *   queue.string_move        a std::string of 40 characters, moved in and
 *                            out: the heap is not touched
 *   mailbox, stack, dynqueue, list
 *   mempool.malloc_free      a block of 32 bytes
 *   heap.new_delete          32 bytes through operator new of the kernel
 *
 ******************************************************************************/
#ifndef __BENCH_G4_TRANSFER_HPP__
#define __BENCH_G4_TRANSFER_HPP__

#include <string>
#include "measure.hpp"

class CTransfer
{
    public:
        struct big_t
        {
            uint32_t word[16];
        };

        struct node_t: mP::sll::node
        {
            uint32_t value;
        };

    public:
        void Run()
        {
            bench::sample s[10];
            uint32_t      u = 1;
            big_t         big {};
            std::string   text( 40, 'x' );
            node_t        node;

            bench::time( s[0], [&] { _queueU32.Send( u, mT::timeout::NONE ); _queueU32.Receive( u, mT::timeout::NONE ); } );
            bench::time( s[1], [&] { _queueBig.Send( big, mT::timeout::NONE ); _queueBig.Receive( big, mT::timeout::NONE ); } );
            bench::time( s[2], [&] { _queueString.Send( std::move( text ), mT::timeout::NONE ); _queueString.Receive( text, mT::timeout::NONE ); } );
            bench::time( s[3], [&] { _mailbox.Send( u, mT::timeout::NONE ); _mailbox.Receive( u, mT::timeout::NONE ); } );
            bench::time( s[4], [&] { _stack.Push( u, mT::timeout::NONE ); _stack.Pop( u, mT::timeout::NONE ); } );
            bench::time( s[5], [&] { _dynqueue.Send( u, mT::timeout::NONE ); _dynqueue.Receive( u, mT::timeout::NONE ); } );
            bench::time( s[6], [&] { _list.AddTail( &node ); _list.RemoveHead( mT::timeout::NONE ); } );
            bench::time( s[7], [&] { _pool.free( _pool.malloc( 32, mT::timeout::NONE ) ); } );
            bench::time( s[8], [&] { delete[] new uint8_t[32]; } );

            bench::report( "queue.u32_send_receive",    s[0] );
            bench::report( "queue.64b_send_receive",    s[1] );
            bench::report( "queue.string_move",         s[2] );
            bench::report( "mailbox.send_receive",      s[3] );
            bench::report( "stack.push_pop",            s[4] );
            bench::report( "dynqueue.send_receive",     s[5] );
            bench::report( "list.add_remove",           s[6] );
            bench::report( "mempool.malloc_free",       s[7] );
            bench::report( "heap.new_delete",           s[8] );
        }

    private:
        mP::queue<uint32_t>      _queueU32    { 8 };
        mP::queue<big_t>         _queueBig    { 8 };
        mP::queue<std::string>   _queueString { 8 };
        mP::mailbox<uint32_t>    _mailbox;
        mP::stack<uint32_t>      _stack       { 8 };
        mP::dynqueue<uint32_t>   _dynqueue;
        mP::sll::list<node_t>    _list;
        mP::mempool<>            _pool        { 1024 };
};

#endif
