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
 * microPlasma configuration file
 *
 * this file is the template of the configuration. every project keeps a copy
 * of its own and edits that one, never the template: several switches change
 * the layout of control blocks, so the kernel, the application and every
 * library built against it must see the same copy, the assembler included
 *
 ******************************************************************************/
#ifndef __microPlasma_cfg_HPP__
#define __microPlasma_cfg_HPP__

/**
 * include files
 *******************************************************************************
 */
/*
 * microGCC.S includes this file, and gcc defines __GNUC__ while assembling -
 * everything below that is not preprocessor must stay out of the assembler
 */
#if ( defined( __ICCARM__ ) || defined( __CC_ARM ) || defined( __GNUC__ ) ) && !defined( __ASSEMBLER__ )

#ifdef STM32L4
    #include "stm32l4xx.h"
#endif

#endif

/**
 * compiler switches
 *******************************************************************************
 */
#define mP_CORTEX_Mx                                    4                       // specifies the CORTEX M core, supported values are
                                                                                // 3: CORTEX M3
                                                                                // 4: CORTEX M4
                                                                                // 7: CORTEX M7
                                                                                // 
                                                                                // this switch does more than select instructions:
                                                                                //   4 and 7 ENABLE the FPU in mC::microCore::run() (SCB->CPACR and
                                                                                //   FPU->FPCCR, automatic state preservation plus lazy stacking) and make
                                                                                //   the PendSV handler save/restore s16-s31. FPU->FPCCR only exists when
                                                                                //   CMSIS defines __FPU_PRESENT, so 4 and 7 REQUIRE a core WITH fpu and a
                                                                                //   project built with an fpu setting. a CORTEX M4 without fpu must be
                                                                                //   configured as 3.
                                                                                //   3 on a core that HAS an fpu is legal as well, but then no task may
                                                                                //   use it.
                                                                                //   CAUTION: 3 does not switch the fpu OFF - microPlasma is not the only
                                                                                //   party that touches CPACR, and a vendor SystemInit() built with
                                                                                //   hardware float enables it before main(). what 3 drops is the s16-s31
                                                                                //   save in the PendSV handler, so a task that uses the fpu anyway shares
                                                                                //   those sixteen registers with every other task. it compiles, it never
                                                                                //   faults, and the float results are wrong only under load.
                                                                                //   7 additionally emits __DSB() around every BASEPRI change, which M7
                                                                                //   requires for the change to take effect before the following __ISB().
                                                                                // 
                                                                                // only 3, 4 and 7 are evaluated; the code tests >= 4 and == 7 only, so any
                                                                                // other value would silently behave like the next lower one. rejected by a
                                                                                // static_assert in 00_mC_lock.hpp

#define mP_HEAP_SIZE                                    0x14000                 // 0: disable microPlasma heap and use thread safe CPP heap (malloc/free) instead
                                                                                //    NOTE: this also gives up the separation of static and dynamic
                                                                                //    allocation - staticalloc() and memalloc() both become malloc(), so the
                                                                                //    front/tail split that keeps allocation at O(1) and holds fragmentation
                                                                                //    down is gone. mP_ENABLE_STATIC_RECYCLE is rejected in this mode
                                                                                // n: use microPlasma heap with the intended size

#define mP_HEAP_ALIGNMENT                               4                       // allocation granularity of all microPlasma heaps
                                                                                // must be a power of 2 and must not be less than 4
                                                                                // consequences: OVERHEAD (the per block header) equals this value,
                                                                                //               MIN_SIZE is twice this value, and every allocation
                                                                                //               is rounded up to a multiple of it
                                                                                // 4: smallest overhead. a double or a 64 bit value on the heap is then
                                                                                //    only word aligned, the AAPCS wants 8. harmless on M3/M4/M7:
                                                                                //    LDRD/STRD and VLDR/VSTR only require word alignment
                                                                                // 8: AAPCS conformant, costs 4 additional header bytes plus up to
                                                                                //    4 rounding bytes per allocation
                                                                                // the stack of a task is 8 byte aligned in both cases: the kernel
                                                                                // aligns its top

#define mP_USER_PROVIDED_HEAP                           0                       // only used if mP_HEAP_SIZE > 0
                                                                                // if set to != 0 the user must provide the heap memory:
                                                                                //
                                                                                // namespace microPlasma::mC
                                                                                // {
                                                                                //     #ifdef __ICCARM__
                                                                                //     extern __no_init uint8_t heapMemory[mP_HEAP_SIZE];
                                                                                //     #else
                                                                                //     extern           uint8_t heapMemory[mP_HEAP_SIZE] __attribute__((section(".noinit")));
                                                                                //     #endif
                                                                                // };  // namespace microPlasma::mC
                                                                                //
                                                                                // !!! CAUTION !!!
                                                                                // heapMemory MUST NOT be initialized if mP_EXTERNAL_HEAP_INIT is != 0!

#define mP_EXTERNAL_HEAP_INIT                           0                       // only used if mP_HEAP_SIZE > 0
                                                                                // normally the microPlasma heap is initialized automatically during system startup,
                                                                                // but this implements an "initialize on first use" ideom which causes unecessary
                                                                                // overhead on each memory allocation call.
                                                                                // By setting mP_EXTERNAL_HEAP_INIT to 1 this overhead is avoided.
                                                                                // In this case the user MUST call
                                                                                // extern "C" void (microPlasma::)HeapInit() (in microPlasma.cpp),
                                                                                // BEFORE the compiler generated runtime initialization is called.
                                                                                // Therefore heapMemory MUST be placed in a non-initialized section.
                                                                                //
                                                                                // the exact requirement is: before the FIRST ALLOCATION. that allocation is
                                                                                // the core control block, built by
                                                                                //   inline microCore::mccb *microCore::_mccb_p = microCore::initialize();
                                                                                // (04_mC_microCore.hpp) during C++ static initialization - so anywhere in
                                                                                // the reset handler, ahead of __iar_program_start, is early enough:
                                                                                //
                                                                                //       LDR     R0, =SystemInit
                                                                                //       BLX     R0
                                                                                //   #if ( ( mP_HEAP_SIZE > 0 ) && ( mP_EXTERNAL_HEAP_INIT != 0 ) )
                                                                                //       LDR     R0, =HeapInit
                                                                                //       BLX     R0
                                                                                //   #endif
                                                                                //       LDR     R0, =__iar_program_start
                                                                                //       BX      R0
                                                                                //
                                                                                // calling it THAT early only works because both heapMemory and the free
                                                                                // list head _head_p are __no_init: the C runtime data initialization runs
                                                                                // AFTER HeapInit() and must not wipe what it built. put either into an
                                                                                // initialized section and the heap is silently erased on the way to main()
                                                                                //
                                                                                // HeapInit() MUST be called EXACTLY ONCE: unlike the initialize on first
                                                                                // use path it carries no guard, so a second call rebuilds the free list
                                                                                // from scratch and silently discards every allocation made so far.

#define mP_APPLICATION_HEAP                             0                       // used to seperate the application's heap from the microPlasma's internal heap
                                                                                // 0: use microPlasma heap
                                                                                // 1: use thread safe CPP heap (malloc/free)
                                                                                // n: use user provided heap with the intended size
                                                                                //    the user must provide the heap memory:
                                                                                //    uint8_t applicationHeap[mP_APPLICATION_HEAP];

#define mP_NVIC_HIGHEST_PRIORITY                        ( ( 1u << __NVIC_PRIO_BITS ) / 2 )
                                                                                // the highest interrupt priority which can be used by ISR's using the microPlasma API
                                                                                // lower number = higher priority
                                                                                // must be > 0; may be equal to mP_NVIC_SYSTEM_PRIORITY,
                                                                                // but never less urgent
                                                                                //
                                                                                // an object is protected up to mP_NVIC_SYSTEM_PRIORITY by default.
                                                                                // if it is used from ISRs of MORE THAN ONE priority, call
                                                                                // EnableCoreLock() on it - otherwise the more urgent ISR can
                                                                                // interrupt the less urgent one in the middle of an operation

#define mP_NVIC_SYSTEM_PRIORITY                         ( ( 1u << __NVIC_PRIO_BITS ) - 2 )
                                                                                // the interrupt priority that locks the scheduler & the system tick interrupts
#define mP_NVIC_SCHEDULER_PRIORITY                      ( ( 1u << __NVIC_PRIO_BITS ) - 1 )
                                                                                // the interrupt priority that locks the scheduler interrupt
                                                                                // SYSTEM may be equal to SCHEDULER, but never less urgent
                                                                                //
                                                                                // the template derives the priorities from the priority bits the device
                                                                                // implements, __NVIC_PRIO_BITS of its header:
                                                                                //    4 bits (STM32): HIGHEST 8, LOWEST 13, SYSTEM 14, SCHEDULER 15
                                                                                //    3 bits        : HIGHEST 4, LOWEST  5, SYSTEM  6, SCHEDULER  7
                                                                                // a project may name numbers instead. all three priorities above must
                                                                                // fit into these bits, i.e. none may exceed ( 1 << __NVIC_PRIO_BITS ) - 1
                                                                                // a value that does not fit is silently truncated when written to
                                                                                // BASEPRI, which disables the affected lock. all rules above are
                                                                                // enforced by static_assert in 00_mC_lock.hpp
                                                                                // CAUTION, not enforced: SCHEDULER must be the least urgent priority of the
                                                                                //          device. a smaller number compiles, but then an interrupt may
                                                                                //          preempt PendSV in the middle of a task switch

#define mP_NVIC_LOWEST_PRIORITY                         ( ( 1u << __NVIC_PRIO_BITS ) - 3 )
                                                                                // the lowest interrupt priority which is higher than the scheduler & system tick priorities
                                                                                // for convenience only, this value is not used by microPlasma

#define mP_NVIC_MAX_IxER                                0                       // the number of ISER & ICER registers used by the NVIC
                                                                                // calculation: [highest IRQn number] / 32 + 1, integer division
                                                                                // example:     FPU_IRQn [=81] / 32 + 1 = 2 + 1 -> mP_NVIC_MAX_IxER = 3
                                                                                // CAUTION: IRQn numbers are 0 based. rounding up N/32 instead gives one
                                                                                //          register too few whenever the highest IRQn is a multiple of 32
                                                                                //          (32, 64, 96, ...), and RegisterIRQn() then writes past the array
                                                                                // minimum value: 1
                                                                                // maximum value: 8
                                                                                // 0: only a single IxER can be addressed
                                                                                //    useful if only one interrupt per object is used or all used interupts
                                                                                //    reside in the same IxER
                                                                                //    this is the NARROW and the FASTEST variant - the object stores the
                                                                                //    IxER addresses themselves, so RegisterIRQn() and every critical
                                                                                //    section skip the irqn >> 5 indexing. it is NOT the smallest one:
                                                                                //    two pointers plus two masks cost 16 bytes per object, while 1 costs
                                                                                //    8 and 2 is break-even
                                                                                //    CAUTION: no check will be performed when registering/unregistering interrupts!

#define mP_ENABLE_STACK_ANALYSIS                        0                       // if set to <> 0 mP::task::GetFreeStack() returns the low water mark
                                                                                // of the free stack of the GIVEN task, in 32 bit words, since that task was
                                                                                // last started. this is a per task value, not a system wide minimum.
                                                                                // the stack is filled with 0xdeadbeef when the task starts and searched for
                                                                                // the watermark on request, so this costs one fill per task start

#define mP_ENABLE_HEAP_ANALYSIS                         0                       // if set to <> 0 and mP_HEAP_SIZE > 0 these global variables are defined for heap analysis
                                                                                // size_t mC::heap::MaxUsedHeap
                                                                                // size_t mC::heap::MinFreeHeap
                                                                                // size_t mC::heap::CurrentUsedHeap
                                                                                // size_t mC::heap::CurrentFreeHeap

#define mP_ENABLE_TASK_LIST                             0                       // if set to <> 0 mP::task::List() will return a list of all created tasks,
                                                                                // otherwise a nullptr is returned

#define mP_ENABLE_MONITOR_ANALYSIS                      0                       // if set to <> 0 mP::task::Missing() reports whether the GIVEN task is
                                                                                // monitored and has not reported in the running round yet,
                                                                                // otherwise false is returned.
                                                                                // requires mP_SUPPORT_TASK_MONITOR: without the monitor there is no
                                                                                // round. the combination is rejected by a static_assert

#define mP_TICKLESS_MODE                                0                       // 0: normal tick mode
                                                                                // 1: true tickless mode, no tick handler will be called, no timeouts are possible
                                                                                //    the user may execute his own ticks by calling mP::kernel::ExecuteTick()

#define mP_GARBAGE_COLLECTION                           UINT32_MAX              // this switch selects WHICH class mC::heap::gc is - system wide,
                                                                                // there is no per instance choice
                                                                                // 0: garbage collection disabled
                                                                                //    the class mC::heap::gc is not declared at all,
                                                                                //    delete/memfree free the memory immediately
                                                                                // n: garbage collection enabled
                                                                                //    delete/memfree will not directly free memory, but link memory pointers
                                                                                //    into a garbage list, up to the maximum memory size of n bytes,
                                                                                //    which will then be processed by the idle task.
                                                                                //    on reaching n, add() collects ONE block synchronously, that is in the
                                                                                //    context of whoever called delete/memfree
                                                                                // UINT32_MAX: garbage collection enabled in recycle mode
                                                                                //    delete/memfree will not directly free memory, but link memory pointers
                                                                                //    into scaled garbage lists; new/memalloc will receive recycled (already allocated
                                                                                //    but freed) memory pointers from the garbage lists if possible.
                                                                                //    this mode has NO byte limit; the lists grow until new/memalloc takes
                                                                                //    memory back or the idle task drains them
                                                                                //    CAUTION: write UINT32_MAX literally. -1 is a SIGNED value in the
                                                                                //             preprocessor and therefore not equal to UINT32_MAX, so it
                                                                                //             silently selects the deferred mode with a huge cap instead
                                                                                // CAUTION: with mP_HEAP_SIZE = 0 there is nothing to recycle: set 0 here
                                                                                //          as well, otherwise every free only waits for the idle task

#define mP_ENABLE_STATIC_RECYCLE                        0                       // 0: heap static memory block recycle disabled
                                                                                // 1: heap static memory block recycle enabled
                                                                                // the static block recycle is a special strategy to handle static memory
                                                                                // blocks which are freed during runtime will not have a negative impact
                                                                                // on the memory allocation O(1) performance at the cost that
                                                                                // that freed static blocks might not be available anymore. The complete
                                                                                // strategy is explained in detail in 01_mC_heap.hpp
                                                                                // requires mP_HEAP_SIZE > 0: without the microPlasma heap there is no
                                                                                // static region, staticalloc() is plain malloc() and there is nothing
                                                                                // to recycle. the combination is rejected by a static_assert.

#define mP_ENABLE_TIMESLICE                             0                       // 0: timeslice is not supported
                                                                                // n: length of the time slice in TICKS - tasks of equal priority are
                                                                                //    switched every n ticks, provided a second one of that priority is
                                                                                //    ready. the slice is reloaded on EVERY context switch, so a task that
                                                                                //    blocks and comes back gets a full slice again
                                                                                // 1: switch on every tick
                                                                                // costs one uint32_t in the core control block, a decrement per tick and
                                                                                // a store per context switch

#define mP_SUPPORT_TASK_ABORT                           0                       // 0: task abort is not supported
                                                                                // 1: task abort is supported

#define mP_SUPPORT_TASK_STORAGE                         0                       // 0: local task storage is not supported
                                                                                // 1: local task storage is supported; a task may hold one entry
                                                                                //    per stored type. entries are allocated on first use and
                                                                                //    released when the last mP::task::storage handle for that
                                                                                //    type goes out of scope

#define mP_SUPPORT_TASK_NAME                            0                       // 0: task name is not supported
                                                                                // n: task name with a maximum length of n characters is supported

#define mP_SUPPORT_TASK_MONITOR                         0                       // 0: task monitor is not supported. the calls compile all the same:
                                                                                //    Monitor(), MonitorSelf() and Alive() do nothing, AllAlive()
                                                                                //    returns true
                                                                                // 1: task monitor is supported; a monitored task reports with
                                                                                //    mP::task::Alive(), and ONE receiver asks with mP::task::AllAlive()
                                                                                //    whether every monitored task has reported - then the next round
                                                                                //    begins. the kernel only counts: the deadline and the reaction
                                                                                //    belong to the receiver, see 06_mP_task.hpp

#define mP_SUPPORT_FLAGS_BUFFER                         0                       // 0, 1: flag buffering disabled
                                                                                // n   : ring buffer with n entries; a blocking Wait() catches up on
                                                                                //       transitions missed while it was blocked. no history between
                                                                                //       Wait() calls, no overrun detection, WaitFromISR() always
                                                                                //       evaluates the most recent entry only

#define mP_SUPPORT_SELECT                               0                       // 0: select is not supported
                                                                                // 1: every component carries one watch pointer (4 bytes), so ONE
                                                                                //    mP::selector can be attached to it - see 03_mC_selector.hpp
                                                                                // 2: as 1, but any number of selectors may watch the same component;
                                                                                //    their watches are chained at the source (4 bytes more per
                                                                                //    watch, a short walk per wake)

#define mP_SUPPORT_INTEGRAL_BUFFER                      0                       // 0, 1: integral buffering disabled
                                                                                // n   : ring buffer with n entries

#define mP_SUPPORT_MUTEX                                0                       // whether an mP::mutex is kept while its owner blocks. an mP::lock is
                                                                                // not, whatever this switch says: it is broken when its owner is blocked
                                                                                // and another task asks for it
                                                                                // 0: mP::mutex compiles but behaves exactly like mP::lock - do not hold
                                                                                //    either across a blocking call
                                                                                // 1: objects created with mC::create::mutex keep their lock while the
                                                                                //    owner blocks; the scheduler skips to the next ready task instead.
                                                                                //    only in this mode does mP::mutex provide mutual exclusion across
                                                                                //    blocking calls. costs one branch in the scheduler

/**
 * namespace
 *******************************************************************************
 */

/**
 * global types
 *******************************************************************************
 */

/**
 * global constants
 *******************************************************************************
 */
#if ( defined( __ICCARM__ ) || defined( __CC_ARM ) || defined( __GNUC__ ) ) && !defined( __ASSEMBLER__ )

constexpr uint32_t mP_TICKS_PER_SECOND      = 1000;
constexpr size_t   mP_MINIMUM_STACK_SIZE    = 128;      // 32 bit words
constexpr size_t   mP_DEFAULT_STACK_SIZE    = 128;      // 32 bit words
constexpr uint32_t mP_DEFAULT_TASK_PRIORITY = 31;       // must be lower than 32
                                                        //  0: highest priority
                                                        // 31: lowest priority
#endif

/**
 * global macros
 *******************************************************************************
 * mP_INLINE and mP_NOINLINE come from microPlasma.hpp; a project may set them
 * here instead
 */

/**
 * global inline functions
 *******************************************************************************
 */

/**
 * general configuration data
 *******************************************************************************
 */

/**
 * namespace end
 *******************************************************************************
 */

#endif

