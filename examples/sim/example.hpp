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
 * FILE DESCRIPTION
 *******************************************************************************
 *
 * the two helpers every example uses
 *
 *   expect( condition, text )   prints "ok   <text>" or "FAIL <text>". the
 *                               lines say in words what holds at that point
 *                               of the example - they are part of what it
 *                               explains
 *   finish()                    prints "END ok", or "END failed <n>" with the
 *                               number of failed expectations, and ends the
 *                               program
 *
 * the output goes through printf(): in the simulator and with a debugger on
 * hardware it appears in the Terminal I/O of C-SPY (semihosting).
 *
 *   example::STACK              the stack of a task that prints, in 32-bit
 *                               words. printf() of the C library needs far
 *                               more than the default of the kernel
 *                               (mP_DEFAULT_STACK_SIZE); a task that never
 *                               prints gets along with less
 *
 ******************************************************************************/
#ifndef __EXAMPLE_HPP__
#define __EXAMPLE_HPP__

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace example
{

constexpr size_t STACK = 512;

inline uint32_t& failures()
{
    static uint32_t count = 0;

    return( count );
}

}   // namespace example

inline void expect( bool condition, const char *text )
{
    std::printf( "%s %s\n", condition ? "ok  " : "FAIL", text );

    if( !condition )
    {
        ++example::failures();
    }
}

[[noreturn]] inline void finish()
{
    uint32_t failed = example::failures();

    if( failed == 0 )
    {
        std::printf( "END ok\n" );
    }
    else
    {
        std::printf( "END failed %u\n", (unsigned) failed );
    }

    std::_Exit( ( failed == 0 ) ? 0 : 1 );
}

#endif
