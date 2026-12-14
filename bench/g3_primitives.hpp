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
 * G3: the primitives without contention - nobody waits, nothing switches.
 * each line is a pair that leaves the object as it found it: give and take,
 * lock and unlock, set and wait for what is set
 *
 ******************************************************************************/
#ifndef __BENCH_G3_PRIMITIVES_HPP__
#define __BENCH_G3_PRIMITIVES_HPP__

#include "measure.hpp"

class CPrimitives
{
    public:
        void Run()
        {
            bench::sample s[12];

            bench::time( s[0],  [this] { _semaphore.Release(); _semaphore.Wait( false, mT::timeout::NONE ); } );
            bench::time( s[1],  [this] { _lock.Lock(); _lock.Unlock(); } );
            bench::time( s[2],  [this] { _mutex.Retain(); _mutex.Release(); } );
            bench::time( s[3],  [this] { _mutexslim.Retain( mT::timeout::NONE ); _mutexslim.Release(); } );
            bench::time( s[4],  [this] { _rdwr.LockReader( mT::timeout::NONE ); _rdwr.UnlockReader(); } );
            bench::time( s[5],  [this] { _rdwr.LockWriter( mT::timeout::NONE ); _rdwr.UnlockWriter(); } );
            bench::time( s[6],  [this] { _flags.Set( 1 ); _flags.Wait( 1u, mT::await::ALL, mT::timeout::NONE ); _flags.Reset( 1 ); } );
            bench::time( s[7],  [this] { _event.Set(); _event.Wait( mT::timeout::NONE ); } );
            bench::time( s[8],  [this] { ++_integral; } );
            bench::time( s[9],  [this] { --_countdown; } );
            bench::time( s[10], []     { mP::task::SignalSelf( 1 ); mP::task::AwaitSignals( 1u, true, mT::timeout::NONE ); } );
            bench::time( s[11], []     { mP::task::NotifySelf(); mP::task::ClearNotification( mT::action::DECREMENT ); } );

            bench::report( "semaphore.release_wait", s[0] );
            bench::report( "lock.lock_unlock",       s[1] );
            bench::report( "mutex.retain_release",   s[2] );
            bench::report( "mutexslim.retain_release", s[3] );
            bench::report( "rdwrlock.reader",        s[4] );
            bench::report( "rdwrlock.writer",        s[5] );
            bench::report( "flags.set_wait_reset",   s[6] );
            bench::report( "event.set_wait",         s[7] );
            bench::report( "integral.increment",     s[8] );
            bench::report( "countdown.decrement",    s[9] );
            bench::report( "signal.self_await",      s[10] );
            bench::report( "notify.self_clear",      s[11] );
        }

    private:
        mP::semaphore         _semaphore;
        mP::lock              _lock;
        mP::mutex             _mutex;
        mP::mutexslim         _mutexslim;
        mP::rdwrlock          _rdwr;
        mP::flags             _flags;
        mP::event             _event { true };           // auto reset: Wait() clears it again
        mP::integral<int32_t> _integral { 0 };
        mP::countdown         _countdown { 0x7FFFFFFF }; // never reaches 0 here
};

#endif
