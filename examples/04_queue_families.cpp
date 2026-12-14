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
 * EXAMPLE 04: the families of the queue
 *******************************************************************************
 *
 * what it shows, on a queue for four items:
 *   - SendToFront() puts an item before the oldest one: it is received next
 *   - Send() waits while the queue is full; with timeout NONE it returns
 *     TIMEOUT at once
 *   - Overwrite() never waits: in a full queue it replaces the OLDEST item;
 *     OverwriteToFront() replaces the NEWEST one and is received next
 *   - the Bulk forms move several items in one step, all or none, and say
 *     INVALID for more items than the queue can ever hold
 *   - ReceiveBulk() waits for all items; when its timeout runs out it takes
 *     what is there and says how many in received
 *   - a FromISR form never waits
 *
 * config: (none)
 *
 ******************************************************************************/
#include "microPlasma.hpp"
#include "example.hpp"

using namespace microPlasma;

mP::queue<int> q( 4 );

namespace
{

// takes everything out and writes it as a string of digits, oldest first
const char *drain()
{
    static char text[16];
    int         items[8];
    size_t      got = 0;

    q.ReceiveBulkFromISR( items, 8, got );

    uint32_t n = 0;

    for( uint32_t i = 0; i < got; ++i )
    {
        n += std::snprintf( text + n, sizeof( text ) - n, "%d", items[i] );
    }

    text[n] = '\0';
    return( text );
}

bool same( const char *a, const char *b )
{
    while( ( *a != '\0' ) && ( *a == *b ) )
    {
        ++a;
        ++b;
    }

    return( *a == *b );
}

}   // namespace

mP::task demo( []( mP::task *, void * )
{
    /*
     * to the back and to the front
     */
    q.Send( 1 );
    q.Send( 2 );
    q.SendToFront( 0 );
    expect( same( drain(), "012" ), "SendToFront( 0 ) is received before 1 and 2" );

    /*
     * a full queue
     */
    q.Send( 1 ); q.Send( 2 ); q.Send( 3 ); q.Send( 4 );
    expect( q.IsFull(), "four items: the queue is full" );
    expect( q.Send( 5, mT::timeout::NONE ) == mT::result::TIMEOUT, "Send() with timeout NONE on a full queue: TIMEOUT at once" );
    expect( q.SendFromISR( 5 ) == mT::result::TIMEOUT,              "SendFromISR() never waits either" );

    expect( q.Overwrite( 5 ) == mT::result::OK, "Overwrite() on a full queue does not wait" );
    expect( same( drain(), "2345" ),            "it replaced the oldest item, the 1" );

    q.Send( 1 ); q.Send( 2 ); q.Send( 3 ); q.Send( 4 );
    q.OverwriteToFront( 9 );
    expect( same( drain(), "9123" ), "OverwriteToFront() replaced the newest item, the 4, and is received first" );

    /*
     * several items in one step
     */
    int three[] = { 1, 2, 3 };
    int five[]  = { 1, 2, 3, 4, 5 };

    expect( q.SendBulk( three, 3, mT::timeout::NONE ) == mT::result::OK,      "SendBulk() of three items into an empty queue" );
    expect( q.SendBulk( three, 3, mT::timeout::NONE ) == mT::result::TIMEOUT, "three more do not fit, and nothing is sent" );
    expect( q.Count() == 3,                                                   "all or none: still three items" );
    expect( q.SendBulk( five, 5, mT::timeout::NONE ) == mT::result::INVALID,  "five can never fit into four: INVALID" );
    drain();

    expect( q.SendBulkToFront( three, 3, mT::timeout::NONE ) == mT::result::OK, "SendBulkToFront() of 1, 2, 3" );
    expect( same( drain(), "321" ),                                             "each went before the one before: 3 is received first" );

    /*
     * taking several items
     */
    int      items[4];
    size_t   received = 0;

    q.Send( 7 ); q.Send( 8 );
    expect( q.ReceiveBulk( items, 4, received, 10 ) == mT::result::TIMEOUT, "ReceiveBulk() of four: only two come within 10 ticks" );
    expect( ( received == 2 ) && ( items[0] == 7 ) && ( items[1] == 8 ),    "when the time ran out it took the two, in order, and says so in received" );
    expect( q.IsEmpty(),                                                    "the queue is empty now" );

    q.Send( 7 );
    expect( q.ReceiveBulkFromISR( items, 4, received ) == mT::result::OK, "ReceiveBulkFromISR() takes what is there" );
    expect( received == 1,                                                "one item, and that is OK for the FromISR form" );

    finish();
}, 10, example::STACK );

int main()
{
    mP::kernel::Run();
}
