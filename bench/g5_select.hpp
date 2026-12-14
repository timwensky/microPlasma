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
 * G5: select() over 2, 4 and 8 queues, an item waiting in the first or in the
 * last of them. the item is sent outside the measurement; what is measured is
 * select() taking it and calling the branch. select.send is the other half:
 * sending the item into a queue the selector watches. needs
 * mP_SUPPORT_SELECT
 *
 * select.wake_2/_8 and select.cycle_2/_8: a more urgent task waits in
 * select() over 2 or 8 queues, another one sends into the last of them.
 * wake: from before Send() to the branch; cycle: until Send() returns, the
 * waiting task has taken the item and waits again
 *
 * select.8_stale: before every call an item is sent into each of the
 * queues 0 to 6 and taken again directly, the item to take is in the last:
 * seven false alarms, the price of a bit whose source somebody else
 * emptied. select.2_shared: the first of two queues holds two items, one
 * is taken, while a more urgent task waits on the same selector for
 * another queue: what a select costs the other waiters of its selector
 *
 ******************************************************************************/
#ifndef __BENCH_G5_SELECT_HPP__
#define __BENCH_G5_SELECT_HPP__

#include "measure.hpp"

#if ( mP_SUPPORT_SELECT != 0 )

class CSelect
{
    public:
        static constexpr uint32_t HIGH  = 5;        // waits in select()
        static constexpr uint32_t LOW   = 6;        // sends into a queue it watches
        static constexpr size_t   STACK = 256;      // in 32-bit words

        /*
         * the tasks end with this group: SHORT_LIVED puts their control blocks
         * and stacks at the dynamic end of the heap, so nothing they give back
         * lies in front of the large free block (see G10)
         */
        static constexpr mT::create CREATE = mT::create::TASK_SUSPENDED | mT::create::SHORT_LIVED;

    public:
        CSelect():
            _selecting( [this]( mP::task *, void * ) { selecting(); }, HIGH, STACK, CREATE ),
            _sending  ( [this]( mP::task *, void * ) { sending();   }, LOW,  STACK, CREATE ),
            _sharing  ( [this]( mP::task *, void * ) { sharing();   }, HIGH, STACK, CREATE )
        {
        }

        void Run()
        {
            for( uint32_t i = 0; i < 8; ++i )
            {
                _selector.Attach( _q[i] );
            }

            bench::sample s[6];

            measure( s[0], 0, [this] { return( select2() ); } );
            measure( s[1], 1, [this] { return( select2() ); } );
            measure( s[2], 0, [this] { return( select4() ); } );
            measure( s[3], 3, [this] { return( select4() ); } );
            measure( s[4], 0, [this] { return( select8() ); } );
            measure( s[5], 7, [this] { return( select8() ); } );

            /*
             * sending the item into a watched queue, the item taken again
             * outside the measurement: a kernel may do part of the work of
             * select() already here
             */
            bench::sample send;

            for( uint32_t i = 0; i < bench::RUNS; ++i )
            {
                uint32_t t0 = bench::cycles();
                _q[0].Send( i, mT::timeout::NONE );
                send.add( bench::cycles() - t0 );

                select2();
            }

            /*
             * select() with a waiting task, see selecting() and sending()
             */
            _selecting.Resume();            // more urgent than the caller: runs at once and waits
            _sending.Resume();
            _selecting.Wait();
            _sending.Wait();

            /*
             * select.8_stale: an item sent into each of the queues 0 to 6 and
             * taken again directly, the item to take in the last one: seven
             * false alarms
             */
            bench::sample stale;

            for( uint32_t i = 0; i < bench::RUNS; ++i )
            {
                uint32_t v;

                for( uint32_t k = 0; k < 7; ++k )
                {
                    _q[k].Send( i, mT::timeout::NONE );
                    _q[k].Receive( v, mT::timeout::NONE );
                }

                _q[7].Send( i, mT::timeout::NONE );

                uint32_t t0 = bench::cycles();
                select8();
                stale.add( bench::cycles() - t0 );
            }

            /*
             * select.2_shared: the first of two queues holds two items, one is
             * taken, and a more urgent task waits on the same selector for an
             * item in another queue, see sharing(). the last item of the first
             * queue is taken at the end, and the waiting task gets its item
             */
            bench::sample shared;

            _sharing.Resume();              // more urgent than the caller: runs at once and waits
            _q[0].Send( 0u, mT::timeout::NONE );
            measure( shared, 0, [this] { return( select2() ); } );
            select2();
            _q[7].Send( 0u, mT::timeout::NONE );
            _sharing.Wait();

            bench::report( "select.send",    send );
            bench::report( "select.2_first", s[0] );
            bench::report( "select.2_last",  s[1] );
            bench::report( "select.4_first", s[2] );
            bench::report( "select.4_last",  s[3] );
            bench::report( "select.8_first", s[4] );
            bench::report( "select.8_last",  s[5] );
            bench::report( "select.wake_2",  _wake[0] );
            bench::report( "select.wake_8",  _wake[1] );
            bench::report( "select.cycle_2", _cycle[0] );
            bench::report( "select.cycle_8", _cycle[1] );
            bench::report( "select.8_stale",  stale );
            bench::report( "select.2_shared", shared );
        }

    private:
        template<class F>
        void measure( bench::sample& s, uint32_t ready, F&& f )
        {
            for( uint32_t i = 0; i < bench::RUNS; ++i )
            {
                _q[ready].Send( i, mT::timeout::NONE );

                uint32_t t0 = bench::cycles();
                f();
                s.add( bench::cycles() - t0 );
            }
        }

        /*
         * waits in select() over 2 queues, then over 8, RUNS times and once more:
         * so every measured round ends with the task waiting in the same
         * select() again, not with it going on to the next one or ending. the
         * branch takes the time from the stamp of sending()
         */
        void selecting()
        {
            for( uint32_t i = 0; i <= bench::RUNS; ++i )
            {
                mP::select( _selector, &_which, mT::timeout::INFINITE,
                            mP::on( _q[0], [this]( uint32_t& v ) { took( 0, v ); } ),
                            mP::on( _q[1], [this]( uint32_t& v ) { took( 0, v ); } ) );
            }

            for( uint32_t i = 0; i <= bench::RUNS; ++i )
            {
                mP::select( _selector, &_which, mT::timeout::INFINITE,
                            mP::on( _q[0], [this]( uint32_t& v ) { took( 1, v ); } ),
                            mP::on( _q[1], [this]( uint32_t& v ) { took( 1, v ); } ),
                            mP::on( _q[2], [this]( uint32_t& v ) { took( 1, v ); } ),
                            mP::on( _q[3], [this]( uint32_t& v ) { took( 1, v ); } ),
                            mP::on( _q[4], [this]( uint32_t& v ) { took( 1, v ); } ),
                            mP::on( _q[5], [this]( uint32_t& v ) { took( 1, v ); } ),
                            mP::on( _q[6], [this]( uint32_t& v ) { took( 1, v ); } ),
                            mP::on( _q[7], [this]( uint32_t& v ) { took( 1, v ); } ) );
            }

        }

        void took( uint32_t n, uint32_t v )
        {
            uint32_t then = _stamp;                     // the stamp first, as in CSwitch

            if( v < bench::RUNS )                       // the last item is not measured
            {
                _wake[n].add( bench::cycles() - then );
            }

            _got = v;
        }

        /*
         * sends RUNS items into the last of 2 queues, then RUNS into the last
         * of 8: each wakes selecting(), which takes it and waits again before
         * Send() returns here. one more item, not measured, lets selecting() go
         * on to the next select() or end
         */
        void sending()
        {
            for( uint32_t n = 0; n < 2; ++n )
            {
                mP::queue<uint32_t>& q    = _q[( n == 0 ) ? 1 : 7];
                uint32_t             last = bench::RUNS;

                for( uint32_t i = 0; i < bench::RUNS; ++i )
                {
                    uint32_t t0 = bench::cycles();

                    _stamp = t0;
                    q.Send( i, mT::timeout::NONE );
                    _cycle[n].add( bench::cycles() - t0 );
                }

                q.Send( last, mT::timeout::NONE );
            }

        }

        /*
         * select.2_shared: waits on the same selector as the measuring task,
         * for an item in the last queue, which comes only at the end. until
         * then it is woken whenever a bit of the selector changes
         */
        void sharing()
        {
            int32_t which = -1;

            mP::select( _selector, &which, mT::timeout::INFINITE,
                        mP::on( _q[7], [this]( uint32_t& v ) { _got = v; } ) );
        }

        mT::result select2()
        {
            return( mP::select( _selector, &_which, mT::timeout::NONE,
                                mP::on( _q[0], [this]( uint32_t& v ) { _got = v; } ),
                                mP::on( _q[1], [this]( uint32_t& v ) { _got = v; } ) ) );
        }

        mT::result select4()
        {
            return( mP::select( _selector, &_which, mT::timeout::NONE,
                                mP::on( _q[0], [this]( uint32_t& v ) { _got = v; } ),
                                mP::on( _q[1], [this]( uint32_t& v ) { _got = v; } ),
                                mP::on( _q[2], [this]( uint32_t& v ) { _got = v; } ),
                                mP::on( _q[3], [this]( uint32_t& v ) { _got = v; } ) ) );
        }

        mT::result select8()
        {
            return( mP::select( _selector, &_which, mT::timeout::NONE,
                                mP::on( _q[0], [this]( uint32_t& v ) { _got = v; } ),
                                mP::on( _q[1], [this]( uint32_t& v ) { _got = v; } ),
                                mP::on( _q[2], [this]( uint32_t& v ) { _got = v; } ),
                                mP::on( _q[3], [this]( uint32_t& v ) { _got = v; } ),
                                mP::on( _q[4], [this]( uint32_t& v ) { _got = v; } ),
                                mP::on( _q[5], [this]( uint32_t& v ) { _got = v; } ),
                                mP::on( _q[6], [this]( uint32_t& v ) { _got = v; } ),
                                mP::on( _q[7], [this]( uint32_t& v ) { _got = v; } ) ) );
        }

    private:
        mP::queue<uint32_t> _q[8] = { mP::queue<uint32_t>( 2 ), mP::queue<uint32_t>( 2 ), mP::queue<uint32_t>( 2 ), mP::queue<uint32_t>( 2 ),
                                      mP::queue<uint32_t>( 2 ), mP::queue<uint32_t>( 2 ), mP::queue<uint32_t>( 2 ), mP::queue<uint32_t>( 2 ) };
        mP::selector        _selector { mT::create::NONE };
        int32_t             _which = -1;
        volatile uint32_t   _got   = 0;
        volatile uint32_t   _stamp = 0;
        bench::sample       _wake[2];
        bench::sample       _cycle[2];
        mP::task            _selecting;
        mP::task            _sending;
        mP::task            _sharing;
};

#endif

#endif
