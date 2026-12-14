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
 * F5: queue sets over 2, 4 and 8 queues - the counterpart of select() in G5.
 * an item waits in the first or in the last queue of the set; it is sent
 * outside the measurement. what is measured is xQueueSelectFromSet(), finding
 * the queue it returned and xQueueReceive() from it - what select() does with
 * its branches. select.send is the other half: sending the item into a queue
 * of a set, which writes the handle of the queue into the set as well.
 *
 * a queue belongs to one set at most: each set has queues of its own, 14 in
 * all, each of length 2 as in G5. needs configUSE_QUEUE_SETS, the image
 * BENCH_SELECT
 *
 * select.wake_2/_8 and select.cycle_2/_8: a more urgent task waits in
 * xQueueSelectFromSet() on the set of 2 or of 8 queues, another one sends into
 * the last of them. wake: from before xQueueSend() until the waiting task has
 * the item; cycle: until xQueueSend() returns, the waiting task has taken the
 * item and waits again. as in G5
 *
 ******************************************************************************/
#ifndef __BENCH_F5_SELECT_HPP__
#define __BENCH_F5_SELECT_HPP__

#include "measure.hpp"
#include "rtos.hpp"

#ifdef BENCH_SELECT

class CSelect
{
    public:
        static constexpr uint32_t LENGTH = 2;
        static constexpr uint32_t HIGH   = 5;       // waits in xQueueSelectFromSet()
        static constexpr uint32_t LOW    = 6;       // sends into a queue of the set
        static constexpr uint32_t STACK  = 256;

    public:
        void Initialize()
        {
            make( _set2, _q2, 2 );
            make( _set4, _q4, 4 );
            make( _set8, _q8, 8 );

            _selecting.Create<CSelect, &CSelect::selecting>( this, rtos::priority( HIGH ), STACK );
            _sending  .Create<CSelect, &CSelect::sending>  ( this, rtos::priority( LOW ),  STACK );
        }

        void Run()
        {
            bench::sample s[6];

            measure( s[0], _set2, _q2, 2, 0 );
            measure( s[1], _set2, _q2, 2, 1 );
            measure( s[2], _set4, _q4, 4, 0 );
            measure( s[3], _set4, _q4, 4, 3 );
            measure( s[4], _set8, _q8, 8, 0 );
            measure( s[5], _set8, _q8, 8, 7 );

            /*
             * sending the item into a queue of a set, the item taken again
             * outside the measurement: here FreeRTOS writes the handle of the
             * queue into the set as well
             */
            bench::sample send;

            for( uint32_t i = 0; i < bench::RUNS; ++i )
            {
                uint32_t t0 = bench::cycles();
                xQueueSend( _q2[0], &i, 0 );
                send.add( bench::cycles() - t0 );

                take( _set2, _q2, 2 );
            }

            /*
             * a waiting task, see selecting() and sending()
             */
            _selecting.Resume();            // more urgent than the caller: runs at once and waits
            _sending.Resume();
            _selecting.Wait();
            _sending.Wait();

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
        }

    private:
        static void make( QueueSetHandle_t& set, QueueHandle_t *q, uint32_t n )
        {
            set = xQueueCreateSet( n * LENGTH );

            for( uint32_t i = 0; i < n; ++i )
            {
                q[i] = xQueueCreate( LENGTH, sizeof( uint32_t ) );
                xQueueAddToSet( q[i], set );
            }
        }

        void measure( bench::sample& s, QueueSetHandle_t set, QueueHandle_t *q, uint32_t n, uint32_t ready )
        {
            for( uint32_t i = 0; i < bench::RUNS; ++i )
            {
                xQueueSend( q[ready], &i, 0 );

                uint32_t t0 = bench::cycles();
                take( set, q, n );
                s.add( bench::cycles() - t0 );
            }
        }

        /*
         * what select() does: the ready queue from the set, the item from it
         */
        void take( QueueSetHandle_t set, QueueHandle_t *q, uint32_t n )
        {
            QueueSetMemberHandle_t member = xQueueSelectFromSet( set, 0 );

            for( uint32_t k = 0; k < n; ++k )
            {
                if( member == q[k] )
                {
                    uint32_t v;

                    xQueueReceive( q[k], &v, 0 );
                    _got = v;
                    break;
                }
            }
        }

        /*
         * waits on the set of 2 queues, then on the set of 8, RUNS times and once
         * more, as in G5: takes the item from the queue the set returns, then the
         * time from the stamp of sending()
         */
        void selecting()
        {
            for( uint32_t n = 0; n < 2; ++n )
            {
                QueueSetHandle_t set   = ( n == 0 ) ? _set2 : _set8;
                QueueHandle_t   *q     = ( n == 0 ) ? _q2 : _q8;
                uint32_t         count = ( n == 0 ) ? 2 : 8;

                for( uint32_t i = 0; i <= bench::RUNS; ++i )
                {
                    QueueSetMemberHandle_t member = xQueueSelectFromSet( set, portMAX_DELAY );

                    for( uint32_t k = 0; k < count; ++k )
                    {
                        if( member == q[k] )
                        {
                            uint32_t v;

                            xQueueReceive( q[k], &v, 0 );

                            uint32_t then = _stamp;     // the stamp first, as in F1

                            if( v < bench::RUNS )       // the last item is not measured
                            {
                                _wake[n].add( bench::cycles() - then );
                            }

                            _got = v;
                            break;
                        }

                    }

                }

            }

        }

        /*
         * sends RUNS items into the last queue of the set of 2, then RUNS into
         * the last of the set of 8: each wakes selecting(), which takes it and
         * waits again before xQueueSend() returns here. one more item, not
         * measured, lets selecting() go on to the next set or end
         */
        void sending()
        {
            for( uint32_t n = 0; n < 2; ++n )
            {
                QueueHandle_t q    = ( n == 0 ) ? _q2[1] : _q8[7];
                uint32_t      last = bench::RUNS;

                for( uint32_t i = 0; i < bench::RUNS; ++i )
                {
                    uint32_t t0 = bench::cycles();

                    _stamp = t0;
                    xQueueSend( q, &i, 0 );
                    _cycle[n].add( bench::cycles() - t0 );
                }

                xQueueSend( q, &last, 0 );
            }

        }

    private:
        QueueSetHandle_t  _set2 = nullptr;
        QueueSetHandle_t  _set4 = nullptr;
        QueueSetHandle_t  _set8 = nullptr;
        QueueHandle_t     _q2[2] {};
        QueueHandle_t     _q4[4] {};
        QueueHandle_t     _q8[8] {};
        volatile uint32_t _got   = 0;
        volatile uint32_t _stamp = 0;
        bench::sample     _wake[2];
        bench::sample     _cycle[2];

        rtos::task        _selecting;
        rtos::task        _sending;
};

#endif

#endif
