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
 * G1: what a task switch costs
 *
 *   switch.yield           two tasks of one priority hand the processor to
 *                          each other with Yield(): half the time from before
 *                          Yield() in one task to the line behind it, the
 *                          other task between
 *   switch.yield_alone     Yield() with no other ready task of the same
 *                          priority: the caller keeps the processor
 *   switch.semaphore       a task releases a semaphore, a more urgent one
 *                          waits on it: from before Release() to the first
 *                          line behind Wait() of the woken task
 *   switch.semaphore_fpu   the same, both tasks use the FPU: the switch saves
 *                          and restores its registers as well
 *   switch.signal          the same with Signal() and AwaitSignals()
 *   switch.notify          the same with Notify() and AwaitNotification()
 *   switch.queue           the same with Send() and Receive() of a queue
 *   switch.mailbox         ... of a mailbox
 *   switch.stack           the same with Push() and Pop() of a stack
 *   switch.dynqueue        the same with Send() and Receive() of a dynqueue
 *   switch.flags           the same with Set() and Wait() of flags; the woken
 *                          task resets the bit after the measurement
 *   cycle.<primitive>      the whole round of each of the above, measured in
 *                          the waking task: from before the wake until it
 *                          returns - the woken task has taken the item, or
 *                          the signal, and waits again
 *   ready.<primitive>      the same wakes, but the waiting task is less urgent
 *                          than the waking one: the wake only makes it ready,
 *                          no switch follows. from before the wake to the line
 *                          behind it; the waking task then sleeps one tick, so
 *                          that the other one takes the item and waits again
 *
 * the tasks are members, made in the constructor and suspended until Run():
 * microPlasma is up before main(), a task can be created anywhere
 *
 ******************************************************************************/
#ifndef __BENCH_G1_SWITCH_HPP__
#define __BENCH_G1_SWITCH_HPP__

#include "measure.hpp"

class CSwitch
{
    public:
        static constexpr uint32_t PAIR  = 10;       // the two tasks that yield to each other
        static constexpr uint32_t HIGH  = 5;        // the task that is woken
        static constexpr uint32_t LOW   = 6;        // the task that wakes it
        static constexpr uint32_t LAZY  = 7;        // waits, less urgent than the task that wakes it
        static constexpr size_t   STACK = 256;      // in 32-bit words: nothing here prints

        /*
         * the tasks end with this group: SHORT_LIVED puts their control blocks
         * and stacks at the dynamic end of the heap, so nothing they give back
         * lies in front of the large free block (see G10)
         */
        static constexpr mT::create CREATE = mT::create::TASK_SUSPENDED | mT::create::SHORT_LIVED;

    public:
        CSwitch():
            _ping   ( [this]( mP::task *, void * ) { ping();   }, PAIR, STACK, CREATE ),
            _pong   ( [this]( mP::task *, void * ) { pong();   }, PAIR, STACK, CREATE ),
            _waiting( [this]( mP::task *, void * ) { waiting(); }, HIGH, STACK, CREATE ),
            _waking ( [this]( mP::task *, void * ) { waking();  }, LOW,  STACK, CREATE ),
            _lazy   ( [this]( mP::task *, void * ) { lazy();    }, LAZY, STACK, CREATE ),
            _eager  ( [this]( mP::task *, void * ) { eager();   }, LOW,  STACK, CREATE )
        {
        }

        /*
         * runs the measurements from a task less urgent than all of them, and
         * prints them
         */
        void Run()
        {
            bench::time( _alone, [] { mP::task::Yield(); } );   // the caller is alone at its priority

            _ping.Resume();                 // more urgent than the caller: both run at once
            _pong.Resume();                 // and wait at _start
            _start.Release( 2 );            // both ready in one step, then they yield to each other
            _ping.Wait();
            _pong.Wait();

            _waiting.Resume();              // more urgent than the caller: runs at once and waits
            _waking.Resume();
            _waiting.Wait();
            _waking.Wait();

            _lazy.Resume();                 // more urgent than the caller: runs at once and waits
            _eager.Resume();
            _lazy.Wait();
            _eager.Wait();

            bench::report( "switch.yield",         _yield );
            bench::report( "switch.yield_alone",   _alone );
            bench::report( "switch.semaphore",     _result[SEMAPHORE] );
            bench::report( "switch.semaphore_fpu", _result[SEMAPHORE_FPU] );
            bench::report( "switch.signal",        _result[SIGNAL] );
            bench::report( "switch.notify",        _result[NOTIFY] );
            bench::report( "switch.queue",         _result[QUEUE] );
            bench::report( "switch.mailbox",       _result[MAILBOX] );
            bench::report( "switch.stack",         _result[STACK_POP] );
            bench::report( "switch.dynqueue",      _result[DYNQUEUE] );
            bench::report( "switch.flags",         _result[FLAGS] );
            bench::report( "cycle.semaphore",      _cycle[SEMAPHORE] );
            bench::report( "cycle.semaphore_fpu",  _cycle[SEMAPHORE_FPU] );
            bench::report( "cycle.signal",         _cycle[SIGNAL] );
            bench::report( "cycle.notify",         _cycle[NOTIFY] );
            bench::report( "cycle.queue",          _cycle[QUEUE] );
            bench::report( "cycle.mailbox",        _cycle[MAILBOX] );
            bench::report( "cycle.stack",          _cycle[STACK_POP] );
            bench::report( "cycle.dynqueue",       _cycle[DYNQUEUE] );
            bench::report( "cycle.flags",          _cycle[FLAGS] );
            bench::report( "ready.semaphore",      _ready[SEMAPHORE] );
            bench::report( "ready.signal",         _ready[SIGNAL] );
            bench::report( "ready.notify",         _ready[NOTIFY] );
            bench::report( "ready.queue",          _ready[QUEUE] );
            bench::report( "ready.mailbox",        _ready[MAILBOX] );
            bench::report( "ready.stack",          _ready[STACK_POP] );
            bench::report( "ready.dynqueue",       _ready[DYNQUEUE] );
            bench::report( "ready.flags",          _ready[FLAGS] );
        }

    private:
        /*
         * NOTE
         * the FPU comes last: a task that has used it once keeps its FPU
         * registers, and every later switch saves and restores them
         */
        enum mode_t { SEMAPHORE, SIGNAL, NOTIFY, QUEUE, MAILBOX, STACK_POP, DYNQUEUE, FLAGS, SEMAPHORE_FPU, MODES };

        /*
         * NOTE
         * only ping measures: from before its Yield() to the line behind it,
         * pong in between - two switches, half of it is one. the time slice
         * may switch between the two at any point; measured within one task,
         * that can only lengthen a value, never shorten it. a stamp handed
         * from one task to the other would shorten one when the slice falls
         * between writing it and yielding
         */
        void ping()
        {
            _start.Wait( false, mT::timeout::INFINITE );

            for( uint32_t i = 0; i < bench::RUNS; ++i )
            {
                uint32_t t0 = bench::cycles();
                mP::task::Yield();
                _yield.add( ( bench::cycles() - t0 + bench::overhead() ) / 2 );
            }

            _done = true;
        }

        void pong()
        {
            _start.Wait( false, mT::timeout::INFINITE );

            while( !_done )
            {
                mP::task::Yield();
            }
        }

        void waiting()
        {
            for( uint32_t mode = 0; mode < MODES; ++mode )
            {
                for( uint32_t i = 0; i < bench::RUNS; ++i )
                {
                    switch( mode )
                    {
                        case SEMAPHORE:
                            _semaphore.Wait( false, mT::timeout::INFINITE );
                            break;

                        case SEMAPHORE_FPU:
                            _semaphore.Wait( false, mT::timeout::INFINITE );
                            bench::fpu( _f );       // this task uses the FPU
                            break;

                        case SIGNAL:
                            mP::task::AwaitSignals( 1u, true );
                            break;

                        case NOTIFY:
                            mP::task::AwaitNotification( mT::action::DECREMENT );
                            break;

                        case QUEUE:
                            _queue.Receive( _value, mT::timeout::INFINITE );
                            break;

                        case MAILBOX:
                            _mailbox.Receive( _value, mT::timeout::INFINITE );
                            break;

                        case STACK_POP:
                            _stack.Pop( _value, mT::timeout::INFINITE );
                            break;

                        case DYNQUEUE:
                            _dynqueue.Receive( _value, mT::timeout::INFINITE );
                            break;

                        case FLAGS:
                            _flags.Wait( 1u, mT::await::ALL, mT::timeout::INFINITE );
                            break;
                    }

                    uint32_t then = _stamp;                     // the stamp first, see turn()

                    _result[mode].add( bench::cycles() - then );

                    if( mode == FLAGS )
                    {
                        _flags.Reset( 1 );          // the next Set() changes them again
                    }

                }
            }
        }

        void waking()
        {
            for( uint32_t mode = 0; mode < MODES; ++mode )
            {
                for( uint32_t i = 0; i < bench::RUNS; ++i )
                {
                    if( mode == SEMAPHORE_FPU )
                    {
                        bench::fpu( _g );           // and so does this one
                    }

                    uint32_t t0 = bench::cycles();

                    _stamp = t0;

                    switch( mode )
                    {
                        case SEMAPHORE:
                        case SEMAPHORE_FPU: _semaphore.Release();             break;
                        case SIGNAL:        mP::task::Signal( _waiting, 1u ); break;
                        case NOTIFY:        mP::task::Notify( _waiting );     break;
                        case QUEUE:         _queue.Send( 1u, mT::timeout::INFINITE );    break;
                        case MAILBOX:       _mailbox.Send( 1u, mT::timeout::INFINITE );  break;
                        case STACK_POP:     _stack.Push( 1u, mT::timeout::INFINITE );    break;
                        case DYNQUEUE:      _dynqueue.Send( 1u, mT::timeout::INFINITE ); break;
                        case FLAGS:         _flags.Set( 1 );                             break;
                    }

                    _cycle[mode].add( bench::cycles() - t0 );     // the woken task has taken it and waits again
                }
            }
        }

        /*
         * the same waits as waiting(), in a task less urgent than the one
         * that wakes it: the wake only makes it ready, it runs while eager()
         * sleeps
         */
        void lazy()
        {
            for( uint32_t mode = 0; mode < SEMAPHORE_FPU; ++mode )
            {
                for( uint32_t i = 0; i < bench::RUNS; ++i )
                {
                    switch( mode )
                    {
                        case SEMAPHORE: _semaphore.Wait( false, mT::timeout::INFINITE );          break;
                        case SIGNAL:    mP::task::AwaitSignals( 1u, true );                       break;
                        case NOTIFY:    mP::task::AwaitNotification( mT::action::DECREMENT );     break;
                        case QUEUE:     _queue.Receive( _value, mT::timeout::INFINITE );          break;
                        case MAILBOX:   _mailbox.Receive( _value, mT::timeout::INFINITE );        break;
                        case STACK_POP: _stack.Pop( _value, mT::timeout::INFINITE );              break;
                        case DYNQUEUE:  _dynqueue.Receive( _value, mT::timeout::INFINITE );       break;
                        case FLAGS:     _flags.Wait( 1u, mT::await::ALL, mT::timeout::INFINITE );
                                        _flags.Reset( 1 );                                        break;
                    }

                }

            }

        }

        /*
         * wakes lazy(), which is less urgent: from before the wake to the line
         * behind it, no task switch follows. the delay of one tick lets
         * lazy() take the item and wait again before the next wake
         */
        void eager()
        {
            for( uint32_t mode = 0; mode < SEMAPHORE_FPU; ++mode )
            {
                for( uint32_t i = 0; i < bench::RUNS; ++i )
                {
                    mP::task::Delay( 1 );

                    uint32_t t0 = bench::cycles();

                    switch( mode )
                    {
                        case SEMAPHORE: _semaphore.Release();                        break;
                        case SIGNAL:    mP::task::Signal( _lazy, 1u );               break;
                        case NOTIFY:    mP::task::Notify( _lazy );                   break;
                        case QUEUE:     _queue.Send( 1u, mT::timeout::INFINITE );    break;
                        case MAILBOX:   _mailbox.Send( 1u, mT::timeout::INFINITE );  break;
                        case STACK_POP: _stack.Push( 1u, mT::timeout::INFINITE );    break;
                        case DYNQUEUE:  _dynqueue.Send( 1u, mT::timeout::INFINITE ); break;
                        case FLAGS:     _flags.Set( 1 );                             break;
                    }

                    _ready[mode].add( bench::cycles() - t0 );
                }

            }

        }

    private:
        volatile uint32_t _stamp = 0;
        volatile float    _f     = 1.0f;
        volatile float    _g     = 1.0f;
        volatile bool     _done  = false;
        bench::sample     _yield;
        bench::sample     _alone;
        bench::sample     _result[MODES];
        bench::sample     _cycle[MODES];
        bench::sample     _ready[MODES];
        mP::semaphore     _semaphore;
        mP::semaphore     _start;

        uint32_t                 _value = 0;
        mP::queue<uint32_t>      _queue    { 8 };
        mP::mailbox<uint32_t>    _mailbox;
        mP::stack<uint32_t>      _stack    { 8 };
        mP::dynqueue<uint32_t>   _dynqueue;
        mP::flags                _flags;

        mP::task          _ping;
        mP::task          _pong;
        mP::task          _waiting;
        mP::task          _waking;
        mP::task          _lazy;
        mP::task          _eager;
};

#endif
