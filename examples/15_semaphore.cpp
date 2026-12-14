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
 * EXAMPLE 15: a counting semaphore
 *******************************************************************************
 *
 * what it shows:
 *   - the count has an upper limit; Release() beyond it is cut off
 *   - Wait( false, timeout ) takes a count, Wait( true, timeout ) only looks
 *   - Release( n ) resumes the n most urgent waiting tasks: the wait list is
 *     sorted by priority
 *   - Reset() sets the count to 0 and resumes nobody - nothing became
 *     available
 *
 * what to watch:
 *   - Wait( 100 ) waits the same way as Wait( false, 100 ): a number is the
 *     timeout. Wait( true, ... ) only looks
 *
 * config: (none)
 *
 ******************************************************************************/
#include "microPlasma.hpp"
#include "example.hpp"

using namespace microPlasma;

mP::semaphore slots( 0, 3 );    // count 0, at most 3
mP::semaphore gate;             // count 0, no limit

char     order[4];
uint32_t count = 0;

mP::task urgent( []( mP::task *, void * )
{
    if( gate.Wait( false, 100 ) == mT::result::OK ) { order[count++] = 'U'; }
}, 10, example::STACK );

mP::task middle( []( mP::task *, void * )
{
    if( gate.Wait( false, 100 ) == mT::result::OK ) { order[count++] = 'M'; }
}, 11, example::STACK );

mP::task relaxed( []( mP::task *, void * )
{
    if( gate.Wait( false, 100 ) == mT::result::OK ) { order[count++] = 'R'; }
}, 12, example::STACK );

mP::task controller( []( mP::task *, void * )
{
    /*
     * the upper limit
     */
    slots.Release( 5 );
    expect( slots.GetCount() == 3, "Release( 5 ) on a semaphore with the limit 3: the count is 3" );

    expect( slots.Wait( true, mT::timeout::NONE ) == mT::result::OK, "Wait( true, ... ) only looks" );
    expect( slots.GetCount() == 3,                                   "the count stays 3" );

    for( uint32_t i = 0; i < 3; ++i )
    {
        slots.Wait( false, mT::timeout::NONE );
    }

    expect( slots.Wait( false, mT::timeout::NONE ) == mT::result::TIMEOUT, "three taken: the fourth Wait() gets TIMEOUT" );

    /*
     * waking by priority
     */
    gate.Release( 2 );
    order[count] = '\0';
    expect( ( order[0] == 'U' ) && ( order[1] == 'M' ) && ( count == 2 ), "Release( 2 ) resumed the two most urgent of the three waiters" );

    gate.Release();
    expect( count == 3, "the third went on with the next Release()" );

    /*
     * reset
     */
    slots.Release( 2 );
    slots.Reset();
    expect( slots.GetCount() == 0, "Reset() set the count to 0" );

    finish();
}, 20, example::STACK );

int main()
{
    mP::kernel::Run();
}
