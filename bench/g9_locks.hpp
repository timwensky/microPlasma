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
 * G9: locks with a waiting task. L, the least urgent of three tasks, holds the
 * lock; H, the most urgent, wants it; M lies between them
 *
 *   contention.lock_substitute       H calls Lock() on an mP::lock that L
 *                                    holds: from before Lock() to L running
 *                                    on in the place of H - the substitution
 *   contention.lock_handoff          from before Unlock() in L to the line
 *                                    behind Lock() in H
 *   contention.lock_inversion        the whole wait of H in Lock() while M
 *                                    wakes to compute WORK cycles and L holds
 *                                    the lock for HOLD cycles more. L runs in
 *                                    the place of H, ahead of M
 *   contention.mutexslim_block       H calls Retain() on an mP::mutexslim that
 *                                    L holds: from before Retain() to L running
 *                                    on - H is suspended
 *   contention.mutexslim_handoff     from before Release() in L to the line
 *                                    behind Retain() in H
 *   contention.mutexslim_inversion   as lock_inversion. mutexslim has no
 *                                    inheritance: M runs before L, and H waits
 *                                    for both
 *
 * L wakes H with a semaphore while it holds the lock; H runs at once and asks
 * for it. M is woken by L only in the inversion measurements
 *
 ******************************************************************************/
#ifndef __BENCH_G9_LOCKS_HPP__
#define __BENCH_G9_LOCKS_HPP__

#include "measure.hpp"

class CLocks
{
    public:
        static constexpr uint32_t HIGH  = 5;        // wants the lock
        static constexpr uint32_t MID   = 6;        // computes in between
        static constexpr uint32_t LOW   = 7;        // holds the lock
        static constexpr size_t   STACK = 256;
        static constexpr uint32_t WORK  = 3000;     // cycles M computes
        static constexpr uint32_t HOLD  = 500;      // cycles L holds the lock once H waits

        /*
         * the tasks end with this group: SHORT_LIVED puts their control blocks
         * and stacks at the dynamic end of the heap, so nothing they give back
         * lies in front of the large free block (see G10)
         */
        static constexpr mT::create CREATE = mT::create::TASK_SUSPENDED | mT::create::SHORT_LIVED;

    public:
        CLocks():
            _high( [this]( mP::task *, void * ) { high(); }, HIGH, STACK, CREATE ),
            _mid ( [this]( mP::task *, void * ) { mid();  }, MID,  STACK, CREATE ),
            _low ( [this]( mP::task *, void * ) { low();  }, LOW,  STACK, CREATE )
        {
        }

        void Run()
        {
            _high.Resume();                 // more urgent than the caller: runs at once and waits
            _mid.Resume();                  // as well
            _low.Resume();
            _low.Wait();
            _high.Wait();
            _mid.Wait();

            bench::report( "contention.lock_substitute",     _block[LOCK] );
            bench::report( "contention.lock_handoff",        _handoff[LOCK] );
            bench::report( "contention.lock_inversion",      _inversion[LOCK] );
            bench::report( "contention.mutexslim_block",     _block[SLIM] );
            bench::report( "contention.mutexslim_handoff",   _handoff[SLIM] );
            bench::report( "contention.mutexslim_inversion", _inversion[SLIM] );
        }

    private:
        enum kind_t { LOCK, SLIM, KINDS };

        void acquire( kind_t kind )
        {
            if( kind == LOCK )
            {
                _lock.Lock();
            }
            else
            {
                _slim.Retain();
            }
        }

        void release( kind_t kind )
        {
            if( kind == LOCK )
            {
                _lock.Unlock();
            }
            else
            {
                _slim.Release();
            }
        }

        /*
         * holds the lock, wakes H, and lets go of it again: RUNS times without M,
         * RUNS times with M, for each kind
         */
        void low()
        {
            for( uint32_t k = 0; k < KINDS; ++k )
            {
                kind_t kind = (kind_t) k;

                for( uint32_t inversion = 0; inversion < 2; ++inversion )
                {
                    for( uint32_t i = 0; i < bench::RUNS; ++i )
                    {
                        acquire( kind );
                        _go.Release();              // H runs at once and asks for the lock
                        _resumed = bench::cycles(); // L again: in the place of H, or H is suspended

                        if( inversion != 0 )
                        {
                            _work.Release();        // M wakes: it runs now only if L does not stand in for H
                            bench::spin( HOLD );
                        }

                        _released = bench::cycles();
                        release( kind );            // H takes the lock and runs at once
                    }
                }
            }
        }

        void high()
        {
            for( uint32_t k = 0; k < KINDS; ++k )
            {
                kind_t kind = (kind_t) k;

                for( uint32_t inversion = 0; inversion < 2; ++inversion )
                {
                    for( uint32_t i = 0; i < bench::RUNS; ++i )
                    {
                        _go.Wait( false, mT::timeout::INFINITE );

                        uint32_t t0 = bench::cycles();
                        acquire( kind );
                        uint32_t t1 = bench::cycles();
                        release( kind );

                        if( inversion != 0 )
                        {
                            _inversion[kind].add( t1 - t0 );
                        }
                        else
                        {
                            _block[kind].add( _resumed - t0 );
                            _handoff[kind].add( t1 - _released );
                        }
                    }
                }
            }
        }

        /*
         * computes WORK cycles each time L wakes it: once per inversion run
         */
        void mid()
        {
            for( uint32_t i = 0; i < KINDS * bench::RUNS; ++i )
            {
                _work.Wait( false, mT::timeout::INFINITE );
                bench::spin( WORK );
            }
        }

    private:
        volatile uint32_t _resumed  = 0;
        volatile uint32_t _released = 0;

        bench::sample     _block[KINDS];
        bench::sample     _handoff[KINDS];
        bench::sample     _inversion[KINDS];

        mP::lock          _lock;
        mP::mutexslim     _slim;
        mP::semaphore     _go;
        mP::semaphore     _work;

        mP::task          _high;
        mP::task          _mid;
        mP::task          _low;
};

#endif
