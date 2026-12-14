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
 * EXAMPLE 19: values to wait on - integral and countdown
 *******************************************************************************
 *
 * what it shows:
 *   - mP::integral<T> behaves like the number it holds; tasks wait for it to
 *     reach a condition: WaitUntil( 10, equal_greater ), AwaitChange() ...
 *   - mP::countdown waits for 0: "wait until the last of N jobs is done"
 *   - unlike every other object, a copy of an integral or a countdown is a
 *     separate value, not a second handle
 *
 * config: (none)
 *
 ******************************************************************************/
#include "microPlasma.hpp"
#include "example.hpp"

using namespace microPlasma;

mP::integral<int32_t> level( 0 );
mP::countdown         jobs( 3 );

bool reachedTen = false;
bool sawChange  = false;

mP::task filler( []( mP::task *, void * )
{
    for( int i = 0; i < 12; ++i )
    {
        ++level;                        // every change resumes the waiting tasks
        mP::task::Delay( 1 );
    }
}, 10, example::STACK );

mP::task watcher( []( mP::task *, void * )
{
    reachedTen = ( level.WaitUntil( 10, mT::integral::equal_greater, 100 ) == mT::result::OK );
}, 11, example::STACK );

mP::task changeWatcher( []( mP::task *, void * )
{
    sawChange = ( level.AwaitChange( 100 ) == mT::result::OK );
}, 12, example::STACK );

void job( uint32_t ticks )
{
    mP::task::Delay( ticks );
    --jobs;                             // one job less
}

mP::task jobA( []( mP::task *, void * ) { job( 5 );  }, 13, example::STACK );
mP::task jobB( []( mP::task *, void * ) { job( 15 ); }, 14, example::STACK );
mP::task jobC( []( mP::task *, void * ) { job( 10 ); }, 15, example::STACK );

mP::task checker( []( mP::task *, void * )
{
    uint32_t begin = mP::kernel::Ticks();

    expect( jobs.Wait( 100 ) == mT::result::OK, "the countdown reached 0" );
    expect( mP::kernel::Ticks() - begin >= 15,  "after the last of the three jobs, at 15 ticks" );

    mP::task::Delay( 20 );
    expect( reachedTen, "the task waiting for 10 or more went on" );
    expect( sawChange,  "the task waiting for any change went on" );
    expect( level == 12, "the integral reads like the number: 12" );

    mP::integral<int32_t> copy( level );
    ++copy;
    expect( ( copy == 13 ) && ( level == 12 ), "a copy is a separate value: counting it up leaves the original" );

    finish();
}, 20, example::STACK );

int main()
{
    mP::kernel::Run();
}
