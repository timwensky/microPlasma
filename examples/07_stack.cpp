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
 * EXAMPLE 07: a stack of objects
 *******************************************************************************
 *
 * what it shows:
 *   - Pop() returns the item pushed last
 *   - Push() waits while the stack is full, and a Pop() wakes it
 *   - the tasks waiting in Push() and in Pop() wait in separate lists: a
 *     Pop() wakes a pusher, a Push() wakes a popper
 *
 * config: (none)
 *
 ******************************************************************************/
#include "microPlasma.hpp"
#include "example.hpp"

using namespace microPlasma;

mP::stack<int> plates( 3 );

bool pushedFourth = false;

mP::task pusher( []( mP::task *, void * )
{
    plates.Push( 1 );
    plates.Push( 2 );
    plates.Push( 3 );

    plates.Push( 4 );           // the stack is full: waits here for a Pop()
    pushedFourth = true;
}, 10, example::STACK );

mP::task popper( []( mP::task *, void * )
{
    int plate = 0;

    expect( plates.IsFull() && !pushedFourth, "three plates, and the pusher waits with the fourth" );

    expect( plates.Pop( plate, mT::timeout::NONE ) == mT::result::OK, "Pop() takes one" );
    expect( plate == 3,                                               "the one pushed last" );
    expect( pushedFourth,                                             "the Pop() woke the pusher, which pushed its fourth plate at once" );

    plates.Pop( plate );
    expect( plate == 4, "so the next Pop() gets the 4" );
    plates.Pop( plate );
    expect( plate == 2, "then the 2" );
    plates.Pop( plate );
    expect( plate == 1, "then the 1" );

    expect( plates.Pop( plate, 5 ) == mT::result::TIMEOUT, "the stack is empty: Pop() gives up after 5 ticks" );

    finish();
}, 20, example::STACK );

int main()
{
    mP::kernel::Run();
}
