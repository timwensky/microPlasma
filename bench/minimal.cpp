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
 * the smallest program with the kernel, for its code size: two tasks and a
 * semaphore between them. run.sh only builds it and reads the map - it is
 * never run. what the vector table and the kernel need besides is here as
 * small as it gets, without the C library's printf()
 *
 ******************************************************************************/
#include "microPlasma.hpp"

using namespace microPlasma;

extern "C"
{
uint32_t SystemCoreClock = 120000000;
void SystemInit( void )       { }
void Fault_Handler( void )    { while( true ) { } }
void EXTI0_IRQHandler( void ) { }
void TIM7_IRQHandler( void )  { }
}

static mP::semaphore beat;

static mP::task giver( []( mP::task *, void * )
{
    while( true )
    {
        mP::task::Delay( 1 );
        beat.Release();
    }
}, 10 );

static mP::task taker( []( mP::task *, void * )
{
    while( true )
    {
        beat.Wait( false, mT::timeout::INFINITE );
    }
}, 11 );

int main()
{
    mP::kernel::Run();
}
