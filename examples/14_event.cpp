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
 * EXAMPLE 14: events - manual reset, auto reset, pulse
 *******************************************************************************
 *
 * what it shows:
 *   - Set() resumes every waiting task, in both modes
 *   - with manual reset the event stays set until Reset(): a later Wait()
 *     returns at once
 *   - with auto reset the event stays set only when nobody was waiting; the
 *     next Wait() then takes it and clears it
 *   - Pulse() resumes the tasks waiting right now and leaves the event clear
 *
 * config: (none)
 *
 ******************************************************************************/
#include "microPlasma.hpp"
#include "example.hpp"

using namespace microPlasma;

mP::event gate;                 // manual reset
mP::event autoEvent( true );    // auto reset
mP::event pulsed;               // manual reset, used with Pulse()

uint32_t gatePassed   = 0;
uint32_t autoPassed   = 0;
uint32_t pulsePassed  = 0;

mP::task gateA(  []( mP::task *, void * ) { if( gate.Wait( 100 ) == mT::result::OK )      { ++gatePassed;  } }, 10, example::STACK );
mP::task gateB(  []( mP::task *, void * ) { if( gate.Wait( 100 ) == mT::result::OK )      { ++gatePassed;  } }, 11, example::STACK );
mP::task autoA(  []( mP::task *, void * ) { if( autoEvent.Wait( 100 ) == mT::result::OK ) { ++autoPassed;  } }, 12, example::STACK );
mP::task pulseA( []( mP::task *, void * ) { if( pulsed.Wait( 100 ) == mT::result::OK )    { ++pulsePassed; } }, 13, example::STACK );
mP::task pulseB( []( mP::task *, void * ) { if( pulsed.Wait( 100 ) == mT::result::OK )    { ++pulsePassed; } }, 14, example::STACK );

mP::task controller( []( mP::task *, void * )
{
    /*
     * manual reset
     */
    gate.Set();
    expect( gatePassed == 2,                               "Set() resumed both tasks waiting at the gate" );
    expect( gate.IsSet(),                                  "with manual reset the gate stays open" );
    expect( gate.Wait( mT::timeout::NONE ) == mT::result::OK, "so a later Wait() passes at once" );
    gate.Reset();
    expect( gate.Wait( mT::timeout::NONE ) == mT::result::TIMEOUT, "after Reset() it is closed again" );

    /*
     * auto reset
     */
    autoEvent.Set();
    expect( autoPassed == 1,      "Set() resumed the task waiting on the auto reset event" );
    expect( !autoEvent.IsSet(),   "a task was waiting: the event did not stay set" );

    autoEvent.Set();
    expect( autoEvent.IsSet(),    "nobody waiting: now the event stays set" );
    expect( autoEvent.Wait( mT::timeout::NONE ) == mT::result::OK, "the next Wait() takes it" );
    expect( !autoEvent.IsSet(),   "and clears it" );

    /*
     * pulse
     */
    pulsed.Pulse();
    expect( pulsePassed == 2, "Pulse() resumed both tasks waiting right now" );
    expect( pulsed.Wait( mT::timeout::NONE ) == mT::result::TIMEOUT, "but the event is not set: a later Wait() does not pass" );

    finish();
}, 20, example::STACK );

int main()
{
    mP::kernel::Run();
}
