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
 * EXAMPLE 08: a queue without a fixed capacity
 *******************************************************************************
 *
 * what it shows:
 *   - mP::dynqueue grows in chunks from the heap as items arrive and gives
 *     them back as they leave; Send() waits only at MAX_SIZE items
 *   - the template parameters: the item type, the items per chunk, the
 *     largest number of items
 *
 * what to watch:
 *   - the heap has to hold every item in flight. running out of it is not
 *     reported - microPlasma does not check, see the user manual, §2.3
 *
 * config: (none)
 *
 ******************************************************************************/
#include "microPlasma.hpp"
#include "example.hpp"
#include <string>

using namespace microPlasma;

mP::dynqueue<int, 4, 10>   bounded;    // chunks of 4 items, at most 10 items
mP::dynqueue<std::string>  lines;      // chunks of 16, no limit but the heap

mP::task demo( []( mP::task *, void * )
{
    int ten[10];

    for( int i = 0; i < 10; ++i )
    {
        ten[i] = i;
    }

    expect( bounded.SendBulk( ten, 10, mT::timeout::NONE ) == mT::result::OK, "ten items fit, in three chunks of four" );
    expect( bounded.Count() == 10,                                           "the queue holds ten" );
    expect( bounded.Send( 10, mT::timeout::NONE ) == mT::result::TIMEOUT,     "the eleventh: MAX_SIZE is reached, Send() would wait" );

    int      items[10];
    size_t   received = 0;

    expect( bounded.ReceiveBulk( items, 10, received, mT::timeout::NONE ) == mT::result::OK, "all ten out in one step" );
    expect( ( items[0] == 0 ) && ( items[9] == 9 ),                                         "in the order they were sent" );

    bounded.SendBulk( ten, 3, mT::timeout::NONE );
    expect( bounded.ReceiveBulk( items, 5, received, 10 ) == mT::result::TIMEOUT, "ReceiveBulk() of five: only three come within 10 ticks" );
    expect( received == 3,                                                        "when the time ran out it took the three that were there" );

    for( int i = 0; i < 100; ++i )
    {
        lines.Send( std::string( "line" ) );
    }

    expect( lines.Count() == 100, "a hundred strings - the queue grew as they came" );

    lines.Purge();
    expect( lines.IsEmpty(), "Purge() destroyed them and gave the chunks back" );

    finish();
}, 10, example::STACK );

int main()
{
    mP::kernel::Run();
}
