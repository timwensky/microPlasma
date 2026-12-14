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
 * microPlasma startup - GCC / armclang port of src/microIAR.s
 *
 *******************************************************************************
 *
 * PendSV_Handler runs at mP_NVIC_SCHEDULER_PRIORITY, the least urgent priority
 * in the system. any non zero BASEPRI therefore masks it, which is exactly the
 * invariant every LockXxx() macro in 00_mC_lock.hpp relies on: a context switch
 * happens ONLY while BASEPRI == 0. see the file description there.
 *
 *******************************************************************************
 *
 * BUILD REQUIREMENTS - all three matter, and two of them fail silently
 *
 * 1. the file MUST keep its capital .S extension, or be assembled with
 *    -x assembler-with-cpp. it includes microPlasma_cfg.hpp and evaluates
 *    mP_CORTEX_Mx, so the C preprocessor has to run over it.
 *
 * 2. the ASSEMBLER include path must point at the SAME microPlasma_cfg.hpp the
 *    compiler sees. every project keeps its own copy of that file, and if the
 *    two paths diverge, mP_CORTEX_Mx can differ between this file and
 *    microCore::run() - the fpu is then enabled by one half and never saved by
 *    the other. nothing detects it; it shows up as wrong float results under
 *    load. the same trap exists on IAR.
 *
 * 3. with mP_CORTEX_Mx >= 4 the assembler must be invoked WITH an fpu
 *    (-mfpu=fpv4-sp-d16 on M4, -mfpu=fpv5-d16 or fpv5-sp-d16 on M7, plus
 *    -mfloat-abi=hard or softfp), otherwise VSTMDB/VLDMIA of s16-s31 are
 *    rejected. no .fpu directive is issued here on purpose: only the project
 *    knows which fpu its core has, and hard coding one would silently override
 *    the command line.
 *
 * .thumb_func below is NOT decoration. without it the handler symbols get an
 * even address, the vector table entry lacks the thumb bit, and the first
 * context switch takes a HardFault.
 *
 ******************************************************************************/

#include <microPlasma_cfg.hpp>

    .syntax unified
    .thumb

    .section .text
    .align  2

    .extern Scheduler

/*
 * PendSV handler: the scheduler
 *******************************************************************************
 */
    .global PendSV_Handler
    .type   PendSV_Handler, %function
    .thumb_func

PendSV_Handler:
    mrs         r0, psp                                         @ PSP = process stack pointer

#if ( mP_CORTEX_Mx >= 4 )
    tst         lr, #0x10                                       @ floating point unit used?
    it          eq
    vstmdbeq    r0!, {s16-s31}                                  @ yes, push high VFP registers on stack
#endif

    stmdb       r0!, {r4-r11, lr}                               @ push core registers

    /*
     * r0 holds the current stack pointer: parameter uint32_t *stack_p of Scheduler
     */

    bl          Scheduler                                       @ schedule the highest priority task

    /*
     * r0 holds the new stack pointer: return value of Scheduler
     */

    ldmia       r0!, {r4-r11, lr}                               @ pop core registers

#if ( mP_CORTEX_Mx >= 4 )
    tst         lr, #0x10                                       @ task uses floating point unit?
    it          eq
    vldmiaeq    r0!, {s16-s31}                                  @ yes, pop high VFP registers
#endif

    msr         psp, r0                                         @ set process stack pointer
    isb

    bx          lr                                              @ exception return

    .size   PendSV_Handler, . - PendSV_Handler


/*
 * service call handler: starts the scheduler
 *******************************************************************************
 */
    .global SVC_Handler
    .type   SVC_Handler, %function
    .thumb_func

SVC_Handler:
    mrs         r0, psp                                         @ PSP = process stack pointer: already prepared in microCore::run()
    isb

    ldmia       r0!, {r4-r11, lr}                               @ pop core registers from stack

    msr         psp, r0                                         @ set the new process stack pointer
    isb

    bx          lr                                              @ return from exception

    .size   SVC_Handler, . - SVC_Handler

    .end
