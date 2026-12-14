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
 * EXAMPLE 27: tickless mode
 *******************************************************************************
 *
 * with mP_TICKLESS_MODE 1 the kernel leaves the SysTick alone: the
 * application counts the ticks itself, with mP::kernel::ExecuteTick() -
 * from a timer of its own, or, as here, from the idle hook.
 *
 * what it shows:
 *   - the idle hook calls ExecuteTick(): time passes while nothing else runs
 *   - delays and timeouts work as always
 *   - a task that computes keeps the clock standing - no tick while it runs.
 *     a low power design wakes up, works, and lets the time pass in idle
 *
 * what to watch:
 *   - the idle hook must not block (user manual, §3.11)
 *
 * config: mP_TICKLESS_MODE=1
 *
 ******************************************************************************/
#include "microPlasma.hpp"
#include "example.hpp"

using namespace microPlasma;

mP::task demo( []( mP::task *, void * )
{
    uint32_t begin = mP::kernel::Ticks();

    mP::task::Delay( 10 );
    expect( mP::kernel::Ticks() - begin == 10, "Delay( 10 ): ten ticks passed, counted by the idle hook" );

    begin = mP::kernel::Ticks();

    for( volatile uint32_t i = 0; i < 100000; ++i )
    {
    }

    expect( mP::kernel::Ticks() == begin, "while this task computed, no tick was counted" );

    finish();
}, 10, example::STACK );

int main()
{
    mP::kernel::IdleHook = []
    {
        mP::kernel::ExecuteTick();      // one tick per round of the idle loop
    };

    mP::kernel::Run();
}
