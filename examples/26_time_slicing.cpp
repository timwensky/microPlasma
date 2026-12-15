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
 * EXAMPLE 26: time slices
 *******************************************************************************
 *
 * two tasks of the same priority compute without ever waiting.
 *
 * what it shows:
 *   - with mP_ENABLE_TIMESLICE (switched on for this example, one tick long)
 *     the tick switches between ready tasks of the same priority: both make
 *     progress
 *   - a more urgent task still runs whenever it is ready
 *
 * what to watch:
 *   - the tick starts once the idle task runs for the first time. a task that
 *     computes from the very start keeps the clock standing: here both wait
 *     one tick first
 *
 * config: mP_ENABLE_TIMESLICE=1
 *
 ******************************************************************************/
#include "microPlasma.hpp"
#include "example.hpp"

using namespace microPlasma;

volatile uint32_t countA = 0;
volatile uint32_t countB = 0;

mP::task computeA( []( mP::task *, void * )
{
    mP::task::Delay( 1 );

    while( true )
    {
        ++countA;                       // never waits
    }
}, 15, example::STACK );

mP::task computeB( []( mP::task *, void * )
{
    mP::task::Delay( 1 );

    while( true )
    {
        ++countB;                       // never waits
    }
}, 15, example::STACK );

mP::task observer( []( mP::task *, void * )
{
    mP::task::Delay( 20 );              // more urgent: it runs when its delay is over

    uint32_t a = countA;
    uint32_t b = countB;

    std::printf( "in 20 ticks: A counted %u, B counted %u\n", (unsigned) a, (unsigned) b );
    expect( ( a > 0 ) && ( b > 0 ), "both made progress: the tick switched between them" );

    finish();
}, 10, example::STACK );

int main()
{
    mP::kernel::Run();
}
