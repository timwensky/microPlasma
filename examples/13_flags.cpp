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
 * EXAMPLE 13: waiting on a pattern of bits
 *******************************************************************************
 *
 * a flags object holds 32 bits that any number of tasks wait on.
 *
 * what it shows:
 *   - Wait( bits, ALL ) until all of them are set, Wait( bits, ANY ) until
 *     one of them is; result_p says which of them were in the state asked for
 *   - Wait( bits, ALL_RESET ) waits for bits to be CLEARED
 *   - the full form Wait( bits, mask, ALL ): the bits selected by mask must
 *     have their value in bits - here "power on and no alarm"
 *   - every change resumes the waiting tasks, each tests its own condition
 *   - SynchronizeTasks(): a rendezvous - each task sets its bit and waits
 *     until all have arrived
 *
 * config: (none)
 *
 ******************************************************************************/
#include "microPlasma.hpp"
#include "example.hpp"

using namespace microPlasma;

constexpr uint32_t POWER = 1u << 0;
constexpr uint32_t LINK  = 1u << 1;
constexpr uint32_t ALARM = 1u << 2;

mP::flags state( ALARM );       // starts with the alarm bit set
mP::flags meeting;

uint32_t anyBits    = 0;
bool     anyDone    = false;
bool     allDone    = false;
bool     resetDone  = false;
bool     readyDone  = false;
uint32_t arrived    = 0;

mP::task anyWaiter( []( mP::task *, void * )
{
    anyDone = ( state.Wait( POWER | LINK, mT::await::ANY, &anyBits, 100 ) == mT::result::OK );
}, 10, example::STACK );

mP::task allWaiter( []( mP::task *, void * )
{
    allDone = ( state.Wait( POWER | LINK, mT::await::ALL, 100u ) == mT::result::OK );
}, 11, example::STACK );

mP::task resetWaiter( []( mP::task *, void * )
{
    resetDone = ( state.Wait( ALARM, mT::await::ALL_RESET, 100u ) == mT::result::OK );
}, 12, example::STACK );

/*
 * power on AND no alarm: the mask selects POWER and ALARM, the pattern says
 * POWER set, ALARM cleared
 */
mP::task readyWaiter( []( mP::task *, void * )
{
    readyDone = ( state.Wait( POWER, POWER | ALARM, mT::await::ALL, 100u ) == mT::result::OK );
}, 13, example::STACK );

/*
 * three tasks meet: each sets its bit, all go on once all three are set
 */
void meet( uint32_t mine )
{
    if( meeting.SynchronizeTasks( mine, 0x7, 100 ) == mT::result::OK )
    {
        arrived |= mine;
    }
}

mP::task first(  []( mP::task *, void * ) { meet( 1 ); }, 14, example::STACK );
mP::task second( []( mP::task *, void * ) { meet( 2 ); }, 15, example::STACK );
mP::task third(  []( mP::task *, void * ) { meet( 4 ); }, 16, example::STACK );

mP::task controller( []( mP::task *, void * )
{
    expect( !anyDone && !allDone && !resetDone && !readyDone, "four tasks wait on the flags" );

    state.Set( POWER );
    expect( anyDone && ( anyBits == POWER ), "POWER set: ANY of POWER and LINK holds, result_p says POWER" );
    expect( !allDone,                        "ALL of POWER and LINK does not hold yet" );
    expect( !readyDone,                      "and power on with the alarm set is not ready" );

    state.Set( LINK );
    expect( allDone, "LINK set as well: ALL holds" );

    state.Reset( ALARM );
    expect( resetDone, "ALARM cleared: the task waiting with ALL_RESET goes on" );
    expect( readyDone, "and so does the one waiting for power on and no alarm" );

    expect( arrived == 0x7, "the three tasks met: each went on once all three had set their bit" );

    finish();
}, 20, example::STACK );

int main()
{
    mP::kernel::Run();
}
