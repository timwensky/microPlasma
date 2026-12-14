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
 * EXAMPLE 01: the first tasks
 *******************************************************************************
 *
 * two tasks at file scope, a delay, and who runs when.
 *
 * what it shows:
 *   - a task defined at file scope starts by itself once main() calls
 *     mP::kernel::Run(); nothing else needs to be called
 *   - priority 0 is the most urgent: of two ready tasks the more urgent one
 *     runs first
 *   - mP::task::Delay( n ) gives the processor away for n ticks; that is the
 *     moment the less urgent task gets its turn
 *   - a task ends when its worker returns
 *
 * config: (none)
 *
 ******************************************************************************/
#include "microPlasma.hpp"
#include "example.hpp"

using namespace microPlasma;

namespace
{

volatile char     order[8];      // who ran when: 'F' for fast, 'S' for slow
volatile uint32_t count = 0;

void note( char who )
{
    order[count++] = who;
}

}   // namespace

/*
 * the more urgent task: three rounds, each followed by a delay of 10 ticks
 */
mP::task fast( []( mP::task *, void * )
{
    for( int round = 0; round < 3; ++round )
    {
        note( 'F' );
        mP::task::Delay( 10 );
    }

    // the worker returns: the task ends here
}, 10, example::STACK );

/*
 * the less urgent task: it runs only while 'fast' is delayed
 */
mP::task slow( []( mP::task *, void * )
{
    note( 'S' );

    uint32_t begin = mP::kernel::Ticks();

    mP::task::Delay( 25 );

    uint32_t slept = mP::kernel::Ticks() - begin;

    order[count] = '\0';
    std::printf( "order of the first 25 ticks: %s\n", (const char *) order );

    expect( order[0] == 'F',                "the more urgent task ran first" );
    expect( order[1] == 'S',                "the less urgent one ran as soon as the other was delayed" );
    expect( count == 4,                     "within 25 ticks 'fast' ran three times, at 0, 10 and 20 ticks" );
    expect( slept == 25,                    "Delay( 25 ) slept 25 ticks" );
    expect( fast.GetState() != mT::state::DELETED, "'fast' still waits for its last delay to run out" );

    mP::task::Delay( 10 );

    expect( fast.GetState() == mT::state::DELETED, "10 ticks later its worker has returned: the task has ended" );

    finish();
}, 20, example::STACK );

int main()
{
    mP::kernel::Run();      // never returns
}
