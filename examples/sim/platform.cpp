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
 * what a board would bring, for the simulator: the clock the kernel derives
 * its tick from, an empty SystemInit() and a handler for every fault. on
 * hardware the startup code and the clock setup of the board take its place.
 *
 * in the simulator the clock is a number only: the tick comes from sim.mac,
 * every 10 000 cycles, whatever SysTick->LOAD says.
 *
 ******************************************************************************/
#include <cstdint>
#include <cstdio>
#include <cstdlib>

extern "C"
{

uint32_t SystemCoreClock = 120000000;

void SystemInit( void )
{
}

void Fault_Handler( void )
{
    std::printf( "FAULT\n" );
    std::_Exit( 3 );
}

}   // extern "C"
