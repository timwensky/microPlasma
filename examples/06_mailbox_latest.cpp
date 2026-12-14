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
 * EXAMPLE 06: a mailbox where the latest value wins
 *******************************************************************************
 *
 * a sensor task measures faster than the display task shows. the display
 * only wants the newest reading, never an old one.
 *
 * what it shows:
 *   - Overwrite() replaces the content of the slot without waiting
 *   - Send() waits for the slot to be free; with a timeout it gives up
 *   - Receive() empties the slot
 *
 * config: (none)
 *
 ******************************************************************************/
#include "microPlasma.hpp"
#include "example.hpp"

using namespace microPlasma;

mP::mailbox<uint32_t> reading;

mP::task sensor( []( mP::task *, void * )
{
    for( uint32_t value = 1; value <= 5; ++value )
    {
        reading.Overwrite( value );         // never waits
    }
}, 10, example::STACK );

mP::task display( []( mP::task *, void * )
{
    uint32_t value = 0;

    expect( reading.Receive( value, 10 ) == mT::result::OK, "the display gets a reading" );
    expect( value == 5,                                    "only the newest one: 1 to 4 were overwritten" );
    expect( reading.IsEmpty(),                             "Receive() emptied the slot" );

    expect( reading.Send( 6u, mT::timeout::NONE ) == mT::result::OK, "Send() into the empty slot" );
    expect( reading.Send( 7u, 10 ) == mT::result::TIMEOUT,            "a second Send() waits for the slot and gives up after 10 ticks" );
    expect( reading.Overwrite( 7u ) == mT::result::OK,                "Overwrite() does not wait" );
    expect( ( reading.Receive( value, mT::timeout::NONE ) == mT::result::OK ) && ( value == 7 ), "the slot holds 7 now" );

    finish();
}, 20, example::STACK );

int main()
{
    mP::kernel::Run();
}
