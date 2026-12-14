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
 * EXAMPLE 22: timeouts and results
 *******************************************************************************
 *
 * every call that can wait takes a timeout in ticks and returns mT::result.
 *
 * what it shows:
 *   - mT::timeout::NONE: test once and return; mT::timeout::INFINITE: wait
 *     without a limit; any other number: wait at most that many ticks
 *   - every result once:
 *       OK       it worked
 *       TIMEOUT  the time ran out
 *       ABORT    Abort() on the object ended the wait
 *       DELETED  the object was disposed while the task waited
 *       INVALID  the call can never succeed as made
 *
 * config: (none)
 *
 ******************************************************************************/
#include "microPlasma.hpp"
#include "example.hpp"

using namespace microPlasma;

mP::queue<int> q( 2 );          // for the timeouts
mP::queue<int> target( 2 );     // two tasks wait on it, for ABORT and DELETED

mT::result aborted  = mT::result::OK;
mT::result disposed = mT::result::OK;

mP::task abortee( []( mP::task *, void * )
{
    int item;

    aborted = target.Receive( item, mT::timeout::INFINITE );
}, 10, example::STACK );

mP::task disposee( []( mP::task *, void * )
{
    int item;

    mP::task::Delay( 15 );                  // starts waiting after the Abort() further down
    disposed = target.Receive( item, mT::timeout::INFINITE );
}, 11, example::STACK );

mP::task demo( []( mP::task *, void * )
{
    int item;

    /*
     * the three kinds of timeout
     */
    uint32_t begin = mP::kernel::Ticks();
    expect( q.Receive( item, mT::timeout::NONE ) == mT::result::TIMEOUT, "NONE: the queue is empty, TIMEOUT at once" );
    expect( mP::kernel::Ticks() == begin,                                "without waiting a single tick" );

    begin = mP::kernel::Ticks();
    expect( q.Receive( item, 7 ) == mT::result::TIMEOUT, "7: TIMEOUT once 7 ticks have passed" );
    expect( mP::kernel::Ticks() - begin == 7,            "exactly 7 ticks later" );

    q.Send( 1 );
    expect( q.Receive( item, mT::timeout::INFINITE ) == mT::result::OK, "INFINITE: there is an item, OK at once" );

    /*
     * ABORT and DELETED
     */
    target.Abort();
    expect( aborted == mT::result::ABORT, "Abort() on the queue: the waiting task got ABORT" );

    mP::task::Delay( 10 );                  // the second task waits now
    target.Dispose();
    expect( disposed == mT::result::DELETED, "Dispose() of the queue: the waiting task got DELETED" );

    /*
     * INVALID
     */
    int three[] = { 1, 2, 3 };
    expect( q.SendBulk( three, 3, mT::timeout::NONE ) == mT::result::INVALID, "three items into a queue of two: INVALID, they can never fit" );

    finish();
}, 20, example::STACK );

int main()
{
    mP::kernel::Run();
}
