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
 * EXAMPLE 09: a list of nodes the application owns
 *******************************************************************************
 *
 * what it shows:
 *   - mP::sll::list links in nodes that derive from mP::sll::node; it copies
 *     nothing and allocates nothing
 *   - RemoveHead() takes the node out; GetHead() only looks at it
 *   - adding a node wakes every waiting task: a task that only looks leaves
 *     the node in place, so more than one waiter can be served by it
 *
 * what to watch:
 *   - a node is in one list at a time, and it must live as long as it is in
 *     the list
 *
 * config: (none)
 *
 ******************************************************************************/
#include "microPlasma.hpp"
#include "example.hpp"

using namespace microPlasma;

struct message_t: mP::sll::node
{
    int id;
};

mP::sll::list<message_t> inbox;

message_t first  { {}, 1 };
message_t second { {}, 2 };

int seenByWatcher = 0;
int takenByWorker = 0;

/*
 * looks at the head and leaves it there
 */
mP::task watcher( []( mP::task *, void * )
{
    message_t *m_p = inbox.GetHead( 100 );

    seenByWatcher = ( m_p != nullptr ) ? m_p->id : -1;
}, 10, example::STACK );

/*
 * takes the head out
 */
mP::task worker( []( mP::task *, void * )
{
    message_t *m_p = inbox.RemoveHead( 100 );

    takenByWorker = ( m_p != nullptr ) ? m_p->id : -1;
}, 11, example::STACK );

mP::task postman( []( mP::task *, void * )
{
    expect( ( seenByWatcher == 0 ) && ( takenByWorker == 0 ), "both tasks wait for a node" );

    inbox.AddTail( &first );

    expect( seenByWatcher == 1, "AddTail() woke the watcher, which looked at node 1" );
    expect( takenByWorker == 1, "and the worker, which took node 1 out" );
    expect( inbox.IsEmpty(),    "so the list is empty again" );

    inbox.AddTail( &first );
    inbox.AddTail( &second );
    expect( inbox.GetHead( mT::timeout::NONE )->id == 1, "two nodes, the first at the head" );
    expect( inbox.GetNext( &first )->id == 2,           "GetNext() walks to the second" );

    message_t *chain_p = inbox.Purge();
    expect( inbox.IsEmpty() && ( chain_p == &first ), "Purge() empties the list at once and returns the former head" );

    finish();
}, 20, example::STACK );

int main()
{
    mP::kernel::Run();
}
