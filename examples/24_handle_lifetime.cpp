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
 * EXAMPLE 24: handles and the lifetime of an object
 *******************************************************************************
 *
 * every primitive is a handle: a reference counted pointer to one control
 * block.
 *
 * what it shows:
 *   - a copy of a handle is the same object, not a new one; an assignment
 *     makes the left handle refer to the object of the right one
 *   - the object lives until its last handle is gone - a task may keep it
 *     alive after the handle that created it went out of scope
 *   - Dispose() empties the object and ends every wait on it with DELETED;
 *     the handles stay valid, operator () sets it up again
 *
 * config: (none)
 *
 ******************************************************************************/
#include "microPlasma.hpp"
#include "example.hpp"

using namespace microPlasma;

mP::queue<int> shared;                 // no memory yet: it gets an object later

mT::result endOfWait = mT::result::OK;

mP::task keeper( []( mP::task *, void * )
{
    int item = 0;

    mP::task::Delay( 1 );
    mP::queue<int> mine( shared );     // a second handle: the task's own reference

    endOfWait = mine.Receive( item, 100 );
}, 10, example::STACK );

mP::task demo( []( mP::task *, void * )
{
    int item = 0;

    {
        mP::queue<int> a( 4 );
        mP::queue<int> b( a );          // the same queue

        b.Send( 7 );
        expect( ( a.Receive( item, mT::timeout::NONE ) == mT::result::OK ) && ( item == 7 ),
                "sent through b, received through a: one queue, two handles" );

        shared = a;                    // the global handle refers to it as well
    }                                   // a and b are gone, the queue is not

    shared.Send( 8 );
    expect( ( shared.Receive( item, mT::timeout::NONE ) == mT::result::OK ) && ( item == 8 ),
            "the queue outlived the handles that made it: shared still holds a reference" );

    mP::task::Delay( 5 );               // the keeper waits on its own handle now
    shared.Dispose();
    expect( endOfWait == mT::result::DELETED, "Dispose() ended the wait of the other task with DELETED" );
    expect( shared.Size() == 0,              "the queue has no memory any more" );

    shared( 2 );
    expect( shared.Send( 9, mT::timeout::NONE ) == mT::result::OK, "operator () set it up again, the handle is still good" );

    finish();
}, 20, example::STACK );

int main()
{
    mP::kernel::Run();
}
