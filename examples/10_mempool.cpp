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
 * EXAMPLE 10: a private heap that can wait
 *******************************************************************************
 *
 * what it shows:
 *   - mP::mempool takes its memory once, at construction; an allocation from
 *     it cannot fail because another part of the system used up the heap
 *   - malloc() waits until a free() makes room
 *   - mallocFromISR() never waits: nullptr when there is no room
 *
 * config: (none)
 *
 ******************************************************************************/
#include "microPlasma.hpp"
#include "example.hpp"

using namespace microPlasma;

mP::mempool<> pool( 256 );

void *firstBlock_p  = nullptr;
void *secondBlock_p = nullptr;

mP::task holder( []( mP::task *, void * )
{
    firstBlock_p = pool.malloc( 200, mT::timeout::NONE );
}, 10, example::STACK );

mP::task waiter( []( mP::task *, void * )
{
    secondBlock_p = pool.malloc( 200 );     // waits: the first block leaves no room
}, 11, example::STACK );

mP::task checker( []( mP::task *, void * )
{
    expect( pool.Size() >= 200,                    "the pool has room for one block of 200 bytes" );
    expect( firstBlock_p != nullptr,               "the first malloc() got its block" );
    expect( secondBlock_p == nullptr,              "the second waits - there is no room for another 200 bytes" );
    expect( pool.mallocFromISR( 200 ) == nullptr,  "mallocFromISR() does not wait: nullptr" );

    pool.free( firstBlock_p );

    expect( secondBlock_p != nullptr, "free() woke the waiting task, and it got the block" );

    pool.free( secondBlock_p );

    finish();
}, 20, example::STACK );

int main()
{
    mP::kernel::Run();
}
