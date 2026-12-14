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
 * EXAMPLE 17: many readers, one writer
 *******************************************************************************
 *
 * what it shows:
 *   - any number of tasks hold the lock for reading at the same time
 *   - a writer holds it alone: it waits while readers hold it
 *   - while a writer holds it, readers wait
 *   - UpgradeToWriter() is not atomic: it gives the read lock back and then
 *     waits for the write lock like anybody else
 *
 * what to watch:
 *   - the lock prefers readers: overlapping readers can keep a writer out for
 *     ever. a writer should use a finite timeout
 *
 * config: (none)
 *
 ******************************************************************************/
#include "microPlasma.hpp"
#include "example.hpp"

using namespace microPlasma;

mP::rdwrlock table;

uint32_t readersInside = 0;
uint32_t mostReaders   = 0;
bool     readerWaited  = false;

void read( uint32_t ticks )
{
    table.LockReader();
    ++readersInside;
    mostReaders = ( readersInside > mostReaders ) ? readersInside : mostReaders;
    mP::task::Delay( ticks );
    --readersInside;
    table.UnlockReader();
}

mP::task readerA( []( mP::task *, void * ) { read( 10 ); }, 10, example::STACK );
mP::task readerB( []( mP::task *, void * ) { read( 10 ); }, 11, example::STACK );

mP::task lateReader( []( mP::task *, void * )
{
    mP::task::Delay( 20 );          // the writer holds the lock from 10 to 30
    uint32_t begin = mP::kernel::Ticks();
    table.LockReader();
    readerWaited = ( mP::kernel::Ticks() - begin ) >= 5;
    table.UnlockReader();
}, 12, example::STACK );

mP::task writer( []( mP::task *, void * )
{
    expect( mostReaders == 2,     "both readers hold the lock at the same time" );
    expect( table.IsReaderLocked(), "IsReaderLocked() says so" );

    expect( table.LockWriter( 5 ) == mT::result::TIMEOUT, "the writer cannot get in while they read: TIMEOUT after 5 ticks" );
    expect( table.LockWriter( 20 ) == mT::result::OK,     "once both have left, it gets the lock" );
    expect( table.IsWriterLocked(),                       "and holds it alone" );

    mP::task::Delay( 20 );
    table.UnlockWriter();
    mP::task::Delay( 1 );
    expect( readerWaited, "a reader that came while the writer held the lock had to wait" );

    /*
     * an upgrade is unlock, then lock
     */
    table.LockReader();
    expect( table.UpgradeToWriter( 5 ) == mT::result::OK, "UpgradeToWriter(): the read lock is given back, the write lock taken" );
    expect( !table.IsReaderLocked() && table.IsWriterLocked(), "now a writer, no reader left" );
    table.UnlockWriter();

    finish();
}, 20, example::STACK );

int main()
{
    mP::kernel::Run();
}
