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
 * the configuration of FreeRTOS for the comparison: set for speed, as one
 * would expect of a comparison, and as close to the template configuration of
 * microPlasma as the two allow
 *
 *   - no checks: no configASSERT, no stack overflow check, no trace, no run
 *     time statistics, no hooks. microPlasma checks nothing either
 *   - the next task found with one instruction (CLZ), 32 priorities, time
 *     slicing off, a tick of 1 ms - as microPlasma
 *   - the barrier at priority 8, as mP_NVIC_HIGHEST_PRIORITY; the kernel
 *     itself at the least urgent priority
 *   - heap_4 of the size of the heap of microPlasma
 *
 * switches, set by run.sh, each image its own build as with microPlasma:
 *   BENCH_SELECT   queue sets, for the counterpart of select() - in FreeRTOS
 *                  they add to every send to a queue, so only this image has
 *                  them
 *   BENCH_TICK     the SysTick handler of FreeRTOS is called through one that
 *                  times it, for the cost of a tick
 *
 * this file is read by the assembler as well (portasm.s): only defines
 * outside the __ICCARM__ part
 *
 ******************************************************************************/
#ifndef FREERTOS_CONFIG_H
#define FREERTOS_CONFIG_H

#ifdef __ICCARM__
#include <stdint.h>
#ifdef __cplusplus
extern "C" uint32_t SystemCoreClock;                                // set by board::setup()
#else
extern uint32_t SystemCoreClock;
#endif
#endif

/*
 * clock and tick
 */
#define configCPU_CLOCK_HZ                          ( SystemCoreClock )
#define configTICK_RATE_HZ                          1000            // as mP_TICKS_PER_SECOND
#define configTICK_TYPE_WIDTH_IN_BITS               TICK_TYPE_WIDTH_32_BITS
#define configUSE_TICKLESS_IDLE                     0               // suppressing the tick when idle is not the tickless mode of microPlasma

/*
 * scheduling
 */
#define configUSE_PREEMPTION                        1
#define configUSE_TIME_SLICING                      0               // as mP_ENABLE_TIMESLICE 0: the tick switches no tasks of equal priority
#define configUSE_PORT_OPTIMISED_TASK_SELECTION     1               // CLZ, as microPlasma
#define configMAX_PRIORITIES                        32              // as microPlasma
#define configIDLE_SHOULD_YIELD                     1
#define configMINIMAL_STACK_SIZE                    128             // words, as mP_MINIMUM_STACK_SIZE
#define configMAX_TASK_NAME_LEN                     8
#define configUSE_TASK_NOTIFICATIONS                1
#define configTASK_NOTIFICATION_ARRAY_ENTRIES       1

/*
 * what the measurements use
 */
#define configUSE_MUTEXES                           1
#define configUSE_RECURSIVE_MUTEXES                 1
#define configUSE_COUNTING_SEMAPHORES               1
#define configUSE_EVENT_GROUPS                      1
#define configUSE_STREAM_BUFFERS                    0
#define configUSE_CO_ROUTINES                       0
#define configQUEUE_REGISTRY_SIZE                   0
#ifdef BENCH_SELECT
#define configUSE_QUEUE_SETS                        1
#else
#define configUSE_QUEUE_SETS                        0
#endif

/*
 * software timers: one task for all of them. its priority is that of the
 * timer of the measurements (priority 3 of microPlasma, see rtos.hpp)
 */
#define configUSE_TIMERS                            1
#define configTIMER_TASK_PRIORITY                   28
#define configTIMER_QUEUE_LENGTH                    4
#define configTIMER_TASK_STACK_DEPTH                256

/*
 * memory: heap_4, as large as mP_HEAP_SIZE of the template
 */
#define configSUPPORT_DYNAMIC_ALLOCATION            1
#define configSUPPORT_STATIC_ALLOCATION             0
#define configTOTAL_HEAP_SIZE                       0x14000
#define configAPPLICATION_ALLOCATED_HEAP            0
#define configHEAP_CLEAR_MEMORY_ON_FREE             0
#define configENABLE_HEAP_PROTECTOR                 0
#define configSTACK_DEPTH_TYPE                      uint32_t

/*
 * no checks, no trace, no hooks
 */
#define configCHECK_FOR_STACK_OVERFLOW              0
#define configCHECK_HANDLER_INSTALLATION            0
#define configUSE_TRACE_FACILITY                    0
#define configGENERATE_RUN_TIME_STATS               0
#define configUSE_STATS_FORMATTING_FUNCTIONS        0
#define configUSE_IDLE_HOOK                         0
#define configUSE_TICK_HOOK                         0
#define configUSE_MALLOC_FAILED_HOOK                0
#define configUSE_DAEMON_TASK_STARTUP_HOOK          0
#define configENABLE_BACKWARD_COMPATIBILITY         0

/*
 * interrupt priorities: 4 bits on the STM32L4. the kernel at the least
 * urgent, the barrier at 8 - an interrupt more urgent than 8 is never held
 * back, and calls nothing of the kernel
 */
#define configPRIO_BITS                             4
#define configKERNEL_INTERRUPT_PRIORITY             ( 15 << ( 8 - configPRIO_BITS ) )
#define configMAX_SYSCALL_INTERRUPT_PRIORITY        ( 8 << ( 8 - configPRIO_BITS ) )

/*
 * the functions the measurements call
 */
#define INCLUDE_vTaskPrioritySet                    1
#define INCLUDE_uxTaskPriorityGet                   1
#define INCLUDE_vTaskDelete                         1
#define INCLUDE_vTaskSuspend                        1
#define INCLUDE_xTaskDelayUntil                     1
#define INCLUDE_vTaskDelay                          1
#define INCLUDE_xTaskGetCurrentTaskHandle           1
#define INCLUDE_xTaskGetSchedulerState              0

/*
 * the handlers of the kernel under the names the vector table of the board
 * uses (board/vectors.c). with BENCH_TICK the SysTick handler is one of the
 * measurements, which calls that of FreeRTOS
 */
#define vPortSVCHandler                             SVC_Handler
#define xPortPendSVHandler                          PendSV_Handler
#ifndef BENCH_TICK
#define xPortSysTickHandler                         SysTick_Handler
#endif

#endif
