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
 * the vector table of the measurements on hardware. the kernel brings
 * SVC_Handler, PendSV_Handler and SysTick_Handler; the measurements use EXTI0
 * (IRQn 6, raised by software through NVIC->STIR) and TIM7 (IRQn 55). every
 * other entry ends the run as a fault.
 *
 ******************************************************************************/
#pragma language=extended
#pragma segment="CSTACK"

extern void __iar_program_start( void );
extern void SVC_Handler( void );
extern void PendSV_Handler( void );
extern void SysTick_Handler( void );
extern void Fault_Handler( void );
extern void EXTI0_IRQHandler( void );
extern void TIM7_IRQHandler( void );

typedef void ( *intfunc )( void );
typedef union { intfunc __fun; void *__ptr; } intvec_elem;

#define F       Fault_Handler
#define F8      F, F, F, F, F, F, F, F

#pragma location = ".intvec"
__root const intvec_elem __vector_table[] =
{
    { .__ptr = __sfe( "CSTACK" ) },
    __iar_program_start,
    F,                      /* NMI */
    F,                      /* HardFault */
    F,                      /* MemManage */
    F,                      /* BusFault */
    F,                      /* UsageFault */
    0, 0, 0, 0,
    SVC_Handler,
    F,                      /* DebugMon */
    0,
    PendSV_Handler,
    SysTick_Handler,

    F, F, F, F, F, F,       /* IRQn 0 to 5 */
    EXTI0_IRQHandler,       /* IRQn 6 */
    F,                      /* IRQn 7 */
    F8, F8, F8, F8, F8,     /* IRQn 8 to 47 */
    F, F, F, F, F, F, F,    /* IRQn 48 to 54 */
    TIM7_IRQHandler,        /* IRQn 55 */
    F8, F8, F8, F8,         /* IRQn 56 to 87 */
    F, F, F, F, F, F, F     /* IRQn 88 to 94 */
};
