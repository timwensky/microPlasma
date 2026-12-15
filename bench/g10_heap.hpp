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
 * G10: the heap as the application sees it - new and delete, each timed by
 * itself, for 16, 128 and 1024 bytes
 *
 *   heap.new_<n>        new uint8_t[n] on a heap in its usual shape: one large
 *                       free block, carved from its end. no block of this size
 *                       waits in the garbage lists
 *   heap.delete_<n>     delete[] of such a block: it goes into the garbage list,
 *                       in recycle mode into the one of its size, and the idle
 *                       task gives it back later. the lists are emptied between
 *                       the measurements, as the idle task does when it gets
 *                       to run
 *   heap.delete_full    in deferred mode only: delete[] of 128 bytes while the
 *                       garbage list is full, the delete gives one block back
 *                       itself. the longest a delete takes
 *   heap.new_holes      new uint8_t[64] with 32 holes of 16 bytes in front of
 *                       the large free block, as static objects deleted at run
 *                       time leave them: the search passes every hole
 *
 ******************************************************************************/
#ifndef __BENCH_G10_HEAP_HPP__
#define __BENCH_G10_HEAP_HPP__

#include "measure.hpp"

class CHeap
{
    public:
        static constexpr uint32_t SIZES  = 3;
        static constexpr uint32_t PAIRS  = 8;       // new and delete of one batch in recycle mode
        static constexpr uint32_t FILL   = 64;      // blocks of 128 bytes deleted untimed: more than the garbage list holds
        static constexpr uint32_t BATCH  = 16;      // deletes timed after them
        static constexpr uint32_t HOLES  = 32;

    public:
        void Run()
        {
            static constexpr size_t SIZE[SIZES] = { 16, 128, 1024 };

            bench::sample created[SIZES];
            bench::sample deleted[SIZES];
            bench::sample holes;

        #if ( mP_GARBAGE_COLLECTION == UINT32_MAX )
            /*
             * new and delete in batches, the lists emptied after each of them.
             * emptying them after every single one throws new and delete out of
             * the cache of the flash accelerator at 120 MHz. the first of a
             * batch brings them back there and is not counted
             */
            for( uint32_t s = 0; s < SIZES; ++s )
            {

                for( uint32_t done = 0; done < bench::RUNS; done += PAIRS - 1 )
                {
                    uint8_t *block[PAIRS];

                    for( uint32_t i = 0; i < PAIRS; ++i )
                    {
                        uint32_t t0 = bench::cycles();
                        uint8_t *p  = new uint8_t[SIZE[s]];
                        uint32_t t1 = bench::cycles();
                        _sink       = p;
                        block[i]    = p;

                        if( ( i > 0 ) && ( done + i <= bench::RUNS ) )
                        {
                            created[s].add( t1 - t0 );
                        }

                    }

                    for( uint32_t i = 0; i < PAIRS; ++i )
                    {
                        _sink       = block[i];
                        uint8_t *p  = _sink;                // in a register before t0
                        uint32_t t0 = bench::cycles();
                        delete[] p;
                        uint32_t t1 = bench::cycles();

                        if( ( i > 0 ) && ( done + i <= bench::RUNS ) )
                        {
                            deleted[s].add( t1 - t0 );
                        }

                    }

                    mP::kernel::GarbageCollection();
                }

            }

        #else
            bench::sample full;

            /*
             * new and delete of one block, the garbage list emptied in between
             */
            for( uint32_t s = 0; s < SIZES; ++s )
            {

                for( uint32_t i = 0; i < bench::RUNS; ++i )
                {
                    uint32_t t0 = bench::cycles();
                    uint8_t *p  = new uint8_t[SIZE[s]];
                    uint32_t t1 = bench::cycles();
                    _sink = p;
                    uint32_t t2 = bench::cycles();
                    delete[] p;
                    uint32_t t3 = bench::cycles();

                    created[s].add( t1 - t0 );
                    deleted[s].add( t3 - t2 );
                    mP::kernel::GarbageCollection();
                }

            }

            /*
             * the garbage list full: from then on every delete gives one block
             * back itself
             */
            for( uint32_t done = 0; done < bench::RUNS; )
            {
                uint8_t *block[FILL + BATCH];

                for( uint32_t i = 0; i < FILL + BATCH; ++i )
                {
                    block[i] = new uint8_t[128];
                }

                for( uint32_t i = 0; i < FILL; ++i )
                {
                    delete[] block[i];
                }

                for( uint32_t i = FILL; i < FILL + BATCH; ++i )
                {
                    uint32_t t0 = bench::cycles();
                    delete[] block[i];
                    uint32_t t1 = bench::cycles();

                    if( done < bench::RUNS )
                    {
                        full.add( t1 - t0 );
                        ++done;
                    }

                }

                mP::kernel::GarbageCollection();
            }

        #endif

            /*
             * 32 holes in front of the large free block: static blocks, every
             * other one given back again
             */
            void *stat[2 * HOLES];

            for( uint32_t i = 0; i < 2 * HOLES; ++i )
            {
                stat[i] = mC::heap::staticalloc( 16 );
            }

            for( uint32_t i = 0; i < 2 * HOLES; i += 2 )
            {
                mC::heap::memfree( stat[i] );
            }

            mP::kernel::GarbageCollection();

            for( uint32_t i = 0; i < bench::RUNS; ++i )
            {
                uint32_t t0 = bench::cycles();
                uint8_t *p  = new uint8_t[64];
                uint32_t t1 = bench::cycles();
                _sink = p;

                holes.add( t1 - t0 );
                delete[] p;
                mP::kernel::GarbageCollection();
            }

            for( uint32_t i = 1; i < 2 * HOLES; i += 2 )
            {
                mC::heap::memfree( stat[i] );
            }

            mP::kernel::GarbageCollection();

            bench::report( "heap.new_16",      created[0] );
            bench::report( "heap.delete_16",   deleted[0] );
            bench::report( "heap.new_128",     created[1] );
            bench::report( "heap.delete_128",  deleted[1] );
            bench::report( "heap.new_1024",    created[2] );
            bench::report( "heap.delete_1024", deleted[2] );
        #if ( mP_GARBAGE_COLLECTION != UINT32_MAX )
            bench::report( "heap.delete_full", full );
        #endif
            bench::report( "heap.new_holes",   holes );
        }

    private:
        uint8_t * volatile _sink = nullptr;         // keeps the compiler from taking new and delete away
};

#endif
