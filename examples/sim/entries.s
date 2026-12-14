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
 * the entries of the vector table for the interrupts the simulator raises.
 *
 * the C-SPY simulator returns wrongly from an exception when the handler ends
 * with the 32-bit POP.W {..., PC}: it switches to the process stack first and
 * then writes the incremented main stack pointer into it. a compiled handler
 * that uses R8 to R11 ends exactly so - the SysTick handler of the kernel
 * among them - and the task that was interrupted continues on a wrong stack.
 * with the 16-bit POP {..., PC} the simulator returns correctly.
 *
 * so each entry calls its handler with BL - the handler then returns to here,
 * not from the exception - and ends the exception itself with the 16-bit POP.
 * on hardware this file is not needed: the vector table names the handlers
 * directly.
 *
 ******************************************************************************/

        RSEG    CODE:CODE(2)
        thumb

        EXTERN  SysTick_Handler
        EXTERN  EXTI0_IRQHandler
        EXTERN  EXTI1_IRQHandler

        PUBLIC  SysTick_Entry
        PUBLIC  EXTI0_Entry
        PUBLIC  EXTI1_Entry

SysTick_Entry:
        push    {r0, lr}                    ; r0 keeps the stack 8 byte aligned
        bl      SysTick_Handler
        pop     {r0, pc}                    ; 16 bit: the exception return the simulator gets right

EXTI0_Entry:
        push    {r0, lr}
        bl      EXTI0_IRQHandler
        pop     {r0, pc}

EXTI1_Entry:
        push    {r0, lr}
        bl      EXTI1_IRQHandler
        pop     {r0, pc}

        END
