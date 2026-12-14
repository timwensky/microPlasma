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
 * EXAMPLE 16: locks and mutexes
 *******************************************************************************
 *
 * what it shows:
 *   - priority inheritance: a less urgent task that owns the mutex runs on
 *     behalf of the more urgent task that waits for it - a task of a
 *     priority in between does not come first
 *   - mP::lock is broken as soon as its owner blocks: it protects a sequence
 *     that does not wait. mP::mutex is kept while its owner waits
 *   - mP::mutexslim has a timeout, and no inheritance
 *
 * the three tasks of the inheritance part: "high" (5) wants the mutex that
 * "low" (20) owns; "medium" (10) becomes ready meanwhile. without
 * inheritance medium would run before low gives the mutex back.
 *
 * config: mP_SUPPORT_MUTEX=1
 *
 ******************************************************************************/
#include "microPlasma.hpp"
#include "example.hpp"

using namespace microPlasma;

mP::lock      shortLock;
mP::mutex     longLock;
mP::mutexslim slim;
mP::event     go;

char     order[8];
uint32_t count = 0;

void note( char who )
{
    order[count++] = who;
}

/*
 * busy for a while without giving the processor away. the loop counts on its
 * own: mP::kernel::Ticks() is not volatile and must not be the condition of
 * a busy wait (user manual, §4.2)
 */
void work()
{
    for( volatile uint32_t i = 0; i < 1000000; ++i )
    {
    }
}

mP::task high( []( mP::task *, void * )
{
    mP::task::Delay( 5 );
    longLock.Retain();          // low owns it: high waits, low runs on its behalf
    note( 'H' );
    longLock.Release();
}, 5, example::STACK );

mP::task medium( []( mP::task *, void * )
{
    mP::task::Delay( 10 );      // ready while low still works with the mutex
    note( 'M' );
}, 10, example::STACK );

mP::task low( []( mP::task *, void * )
{
    /*
     * the tick starts once the idle task runs for the first time; a task that
     * works right from the start would keep the clock standing
     */
    mP::task::Delay( 1 );

    longLock.Retain();
    work();                     // high starts waiting at tick 5, medium is ready at 10
    note( 'L' );
    longLock.Release();
}, 20, example::STACK );

bool shortTaken = false;
bool longTaken  = false;

mP::task contender( []( mP::task *, void * )
{
    go.Wait();

    shortLock.Lock();           // returns once the owner sleeps: the lock is broken
    shortTaken = true;
    shortLock.Unlock();

    longLock.Retain();          // the owner sleeps as well, but it keeps the mutex
    longTaken = true;
    longLock.Release();
}, 25, example::STACK );

mP::task checker( []( mP::task *, void * )
{
    high.Wait( 200 );
    medium.Wait( 200 );

    order[count] = '\0';
    std::printf( "order: %s\n", order );
    expect( ( order[0] == 'L' ) && ( order[1] == 'H' ) && ( order[2] == 'M' ),
            "low finished and gave the mutex to high before medium ran: inheritance" );

    /*
     * a lock is broken by blocking, a mutex is not
     */
    shortLock.Lock();
    longLock.Retain();
    go.Set();                   // the contender wants both now
    mP::task::Delay( 5 );       // the owner blocks
    expect( shortTaken,  "while the owner slept, the other task got the lock" );
    expect( !longTaken,  "but not the mutex" );
    longLock.Release();
    expect( longTaken,   "after Release() it got the mutex as well" );
    shortLock.Unlock();         // the lock was broken: this changes nothing

    /*
     * a timeout
     */
    expect( slim.Retain( mT::timeout::NONE ) == mT::result::OK, "mutexslim taken" );

    mP::task helper( []( mP::task *, void * )
    {
        expect( slim.Retain( 5 ) == mT::result::TIMEOUT, "another task gives up after 5 ticks" );
    }, 24, example::STACK );

    mP::task::Delay( 10 );
    slim.Release();
    expect( slim.IsReleased(), "Release() made it free" );

    finish();
}, 26, example::STACK );

int main()
{
    mP::kernel::Run();
}
