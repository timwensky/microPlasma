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
 * microPlasma startup
 *
 *******************************************************************************
 *
 * PendSV_Handler runs at mP_NVIC_SCHEDULER_PRIORITY, the least urgent priority
 * in the system. any non zero BASEPRI therefore masks it, which is exactly the
 * invariant every LockXxx() macro in 00_mC_lock.hpp relies on: a context switch
 * happens ONLY while BASEPRI == 0. see the file description there.
 *
 ******************************************************************************/

#include <microPlasma_cfg.hpp>

	RSEG    CODE:CODE(2)
	thumb

	EXTERN Scheduler

/*
 * PendSV handler: the scheduler
 *******************************************************************************
 */
    PUBLIC PendSV_Handler

PendSV_Handler:
    mrs         r0, psp                                         ; PSP = process stack pointer

#if ( mP_CORTEX_Mx >= 4 )
    tst         lr, #0x10                                       ; floating point unit used?
    it          eq
    vstmdbeq    r0!, {s16-s31}                                  ; yes, push high VFP registers on stack
#endif

    stmdb       r0!, {r4-r11, lr}                               ; push core registers

    /*
     * r0 holds the current stack pointer: parameter uint32_t *stack_p of Scheduler
     */

    bl          Scheduler                                       ; schedule the highest priority task

    /*
     * r0 holds the new stack pointer: return value of Scheduler
     */

    ldmia       r0!, {r4-r11, lr}                               ; pop core registers

#if ( mP_CORTEX_Mx >= 4 )
    tst         lr, #0x10                                       ; task uses floating point unit?
    it          eq
    vldmiaeq    r0!, {s16-s31}                                  ; yes, pop high VFP registers
#endif

    msr         psp, r0                                         ; set process stack pointer
    isb

    bx          lr                                              ; exception return


/*
 * service call handler: starts the scheduler
 *******************************************************************************
 */
	PUBLIC SVC_Handler

SVC_Handler:
    mrs         r0, psp                                         ; PSP = process stack pointer: already prepared in microCore::run()
    isb

    ldmia       r0!, {r4-r11, lr}                               ; pop core registers from stack

    msr         psp, r0                                         ; set the new process stack pointer
    isb

    bx          lr                                              ; return from exception

    END
