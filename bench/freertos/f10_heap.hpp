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
 * F10: the heap of FreeRTOS - the counterpart of G10. pvPortMalloc() and
 * vPortFree() of heap_4, each timed by itself
 *
 *   heap.new_<n>        pvPortMalloc( n ), the heap in one large free block
 *   heap.delete_<n>     vPortFree() of it: FreeRTOS gives the block back at
 *                       once, there is no garbage list
 *   heap.new_holes      pvPortMalloc( 64 ) with 32 holes of 16 bytes in front
 *                       of the large free block: every other of 64 blocks
 *                       given back
 *
 * heap.delete_full has no counterpart: vPortFree() always gives back at once
 *
 ******************************************************************************/
#ifndef __BENCH_F10_HEAP_HPP__
#define __BENCH_F10_HEAP_HPP__

#include "measure.hpp"
#include "rtos.hpp"

class CHeap
{
    public:
        static constexpr uint32_t SIZES = 3;
        static constexpr uint32_t HOLES = 32;

    public:
        void Run()
        {
            static constexpr size_t SIZE[SIZES] = { 16, 128, 1024 };

            bench::sample created[SIZES];
            bench::sample deleted[SIZES];
            bench::sample holes;

            for( uint32_t s = 0; s < SIZES; ++s )
            {

                for( uint32_t i = 0; i < bench::RUNS; ++i )
                {
                    uint32_t t0 = bench::cycles();
                    void    *p  = pvPortMalloc( SIZE[s] );
                    uint32_t t1 = bench::cycles();
                    _sink = p;
                    uint32_t t2 = bench::cycles();
                    vPortFree( p );
                    uint32_t t3 = bench::cycles();

                    created[s].add( t1 - t0 );
                    deleted[s].add( t3 - t2 );
                }

            }

            void *block[2 * HOLES];

            for( uint32_t i = 0; i < 2 * HOLES; ++i )
            {
                block[i] = pvPortMalloc( 16 );
            }

            for( uint32_t i = 0; i < 2 * HOLES; i += 2 )
            {
                vPortFree( block[i] );
            }

            for( uint32_t i = 0; i < bench::RUNS; ++i )
            {
                uint32_t t0 = bench::cycles();
                void    *p  = pvPortMalloc( 64 );
                uint32_t t1 = bench::cycles();
                _sink = p;

                holes.add( t1 - t0 );
                vPortFree( p );
            }

            for( uint32_t i = 1; i < 2 * HOLES; i += 2 )
            {
                vPortFree( block[i] );
            }

            bench::report( "heap.new_16",      created[0] );
            bench::report( "heap.delete_16",   deleted[0] );
            bench::report( "heap.new_128",     created[1] );
            bench::report( "heap.delete_128",  deleted[1] );
            bench::report( "heap.new_1024",    created[2] );
            bench::report( "heap.delete_1024", deleted[2] );
            bench::report( "heap.new_holes",   holes );
        }

    private:
        void * volatile _sink = nullptr;            // keeps the compiler from taking malloc and free away
};

#endif
