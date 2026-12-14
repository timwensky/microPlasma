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
 * microPlasma LEVEL 0: mC::lock
 *
 *******************************************************************************
 *
 * THE INVARIANT THE WHOLE SYSTEM RESTS ON
 *
 * a context switch happens ONLY while BASEPRI == 0.
 *
 * PendSV runs at mP_NVIC_SCHEDULER_PRIORITY, the least urgent priority in the
 * system, so ANY non zero BASEPRI masks it. that is what turns every LockXxx()
 * below into a valid mutual exclusion between tasks: as long as a lock is
 * held, the scheduler cannot run and the holder cannot be preempted by another
 * task. invokeScheduler() therefore only pends PendSV - it takes effect when
 * the outermost lock is released.
 * this also means the priorities must keep their order, see the static_asserts
 * further down: mP_NVIC_SCHEDULER_PRIORITY has to stay the least urgent one.
 *
 *******************************************************************************
 *
 * THE BARRIERS OF THE CORE
 *
 * a write that RAISES the execution priority takes effect with the write
 * itself, the next instruction already runs masked. that is what the
 * architecture defines for MSR and CPS (ARMv7-M Architecture Reference
 * Manual, "Visibility of changes in execution priority"), and ARM names no
 * barrier for it (Application Note 321, "Disabling interrupts using CPS and
 * MSR instructions"). the lock functions therefore carry neither __DSB() nor
 * __ISB() - an __ISB() refills the pipeline and would be paid on every lock.
 *
 * a write that LOWERS the execution priority is only guaranteed to be
 * visible behind an __ISB(). the unlock functions keep it: at the outermost
 * unlock the pending PendSV has to be taken right there, before the task
 * runs on - see the invariant above.
 *
 * EXCEPTION, Cortex-M7 r0p0 and r0p1 (erratum 837070): a raise of BASEPRI
 * takes effect one instruction late there. these cores are not taken care
 * of by default. to run on one of them, enable the two lines that are
 * commented out in each of the four lock functions: the instruction behind
 * the write then is a barrier again and not the first one of the locked
 * region. SCB->CPUID holds the revision of the core.
 *
 *******************************************************************************
 *
 * THE COMPILER BARRIER
 *
 * the writes of BASEPRI and PRIMASK below are intrinsics. they change a
 * register of the core and tell the compiler nothing about the memory, so the
 * compiler keeps a value in a register across them:
 *  - a value read in front of a lock is not read again inside the lock
 *  - a value written inside a lock is not read again behind the unlock,
 *    although the task may have been switched out right there and another
 *    task or an interrupt may have changed it. a wait loop like
 *        while( activeTask_p->result == mT::result::RETRY )
 *    then tests the value from before the switch
 * __DSB() and __ISB() do not help: they are barriers of the core, not of the
 * compiler.
 *
 * every lock and unlock function therefore carries __COMPILER_BARRIER() of
 * CMSIS. it emits no instruction, it only makes the compiler finish its
 * stores and read every value again:
 *  - lock:   behind the write, for the values read inside the lock
 *  - unlock: in front of the write, so every store of the locked region is
 *            done before the lock opens, and behind it, for the values read
 *            after the lock
 * do NOT remove one of them. the guarded variant of the OPTIMIZATION NOTE
 * further down needs them as well, outside of its condition.
 *
 ******************************************************************************/
#ifndef __mC_lock_HPP__
#define __mC_lock_HPP__

/**
 * include files
 *******************************************************************************
 */

/**
 * namespace
 *******************************************************************************
 */
namespace microPlasma
{
namespace mC
{
/**
 * global types
 *******************************************************************************
 */

/**
 * global constants
 *******************************************************************************
 */

/**
 * global macros
 *******************************************************************************
 */
#define LockGeneric( __generic )                                \
{                                                               \
    [[maybe_unused]] uint32_t __genericpri = mC::lock::lockGeneric( __generic );

#define LockScheduler()                                         \
{                                                               \
    [[maybe_unused]] uint32_t __schedulerpri = mC::lock::lockScheduler();

    #define LockSystem()                                        \
    {                                                           \
        [[maybe_unused]] uint32_t __systempri = mC::lock::lockSystem();

        #define LockCore()                                      \
        {                                                       \
            [[maybe_unused]] uint32_t __corepri = mC::lock::lockCore();

            #define LockInterrupts()                            \
            {                                                   \
                [[maybe_unused]] uint32_t __primask = mC::lock::lockInterrupts();

            #define UnlockInterrupts()                          \
                mC::lock::unlockInterrupts( __primask );        \
            }

        #define UnlockCore()                                    \
            mC::lock::unlockCore( __corepri );                  \
        }

    #define UnlockSystem()                                      \
        mC::lock::unlockSystem( __systempri );                  \
    }

#define UnlockScheduler()                                       \
    mC::lock::unlockScheduler( __schedulerpri );                \
}

#define UnlockGeneric()                                         \
    mC::lock::unlockGeneric( __genericpri );                    \
}

/**
 * global variables
 *******************************************************************************
 */

/**
 * global inline functions
 *******************************************************************************
 */

/**
 * interface & classes
 *******************************************************************************
 */
class lock final
{
    public:
        static const uint32_t CLP = mP_NVIC_HIGHEST_PRIORITY;   // Core Lock Priority     : the lock that locks the microPlasma system and any interrupt using the microPlasma API
        static const uint32_t SHP = mP_NVIC_SYSTEM_PRIORITY;    // System High Priority   : the lock that locks the microPlasma system
        static const uint32_t SLP = mP_NVIC_SCHEDULER_PRIORITY; // Scheduler Lock Priority: the lock that only locks the scheduler

        /*
         * configuration check
         *******************************************************************
         * the three priorities must be ordered and must fit into the NVIC
         * priority bits implemented by the device, otherwise MSR BASEPRI_MAX
         * receives a truncated value and the affected lock silently does
         * nothing (a value whose lower 8 bits are zero is not written at all)
         */
        static_assert( CLP > 0,
                       "mP_NVIC_HIGHEST_PRIORITY must not be 0: MSR BASEPRI_MAX ignores a zero value, so lockCore() would do nothing" );

        static_assert( CLP <= SHP,
                       "mP_NVIC_HIGHEST_PRIORITY must not be less urgent (numerically higher) than mP_NVIC_SYSTEM_PRIORITY" );

        static_assert( SHP <= SLP,
                       "mP_NVIC_SYSTEM_PRIORITY must not be less urgent (numerically higher) than mP_NVIC_SCHEDULER_PRIORITY" );

        static_assert( SLP < ( 1u << __NVIC_PRIO_BITS ),
                       "the mP_NVIC_* priorities do not fit into the __NVIC_PRIO_BITS implemented by this device" );

        static_assert( ( mP_CORTEX_Mx == 3 ) || ( mP_CORTEX_Mx == 4 ) || ( mP_CORTEX_Mx == 7 ),
                       "mP_CORTEX_Mx must be 3, 4 or 7: the code only tests >= 4 and == 7, so any other value would silently behave like the next lower one" );

    public:
        /*
         * OPTIMIZATION NOTE for CORTEX M7 - deliberately NOT active
         *******************************************************************
         *
         * an unlock writes back the BASEPRI its lock had found. if that lock
         * was NESTED inside one of equal or more urgent priority, it changed
         * nothing - and its unlock writes the value BASEPRI already holds.
         * that write changes nothing either, but the barriers behind it run
         * anyway. nested locks are frequent here: createTimer() holds
         * LockSystem() (SHP) while createStack() -> staticalloc() takes
         * LockScheduler() (SLP), every heap call from inside a locked
         * region does the same, and enterCriticalSection() nests LockCore()
         * inside its own generic lock.
         *
         * on M7 that pair is expensive: DSB waits for the store buffer to
         * drain, ISB refills a 6 stage pipeline plus the instruction cache.
         * together roughly 15..35 cycles - against 3 cycles for the entire
         * rest of the function. guarding the barriers therefore pays:
         *
         *     static void unlockScheduler( uint32_t priority )
         *     {
         *         __COMPILER_BARRIER();
         *
         *         if( priority != __get_BASEPRI() )
         *         {
         *             __set_BASEPRI( priority );
         *             __DSB();
         *             __ISB();
         *         }
         *
         *         __COMPILER_BARRIER();
         *     }
         *
         * the same guard fits unlockGeneric/unlockSystem/unlockCore.
         * note that it keeps the barrier exactly where it is load bearing:
         * the OUTERMOST unlock, which is the point at which the pending
         * PendSV must be taken - see the file description above. an unlock
         * that leaves BASEPRI as it is cannot release anything, so skipping
         * its barrier is safe. both __COMPILER_BARRIER() stay outside of the
         * condition: they are for the compiler, and the compiler cannot know
         * which unlock is a nested one.
         *
         * the lock functions need no guard: they carry no barriers of the
         * core, and MSR BASEPRI_MAX already is the conditional write.
         *
         * WHY IT IS NOT ACTIVE
         *
         * the guard costs a few cycles (MRS, compare, branch) on every unlock
         * that does change BASEPRI, where the barrier has to run regardless.
         * the balance therefore depends entirely on the core:
         *
         *   M3/M4 - no DSB, a single ISB is only 3..5 cycles. the guard
         *           saves about as much when nested as it costs when not,
         *           so it would only pay off if the nested unlocks clearly
         *           outnumber the others. not worth it.
         *   M7    - saves 13..33 cycles when nested against those few
         *           cycles, so it pays off from roughly 1:5 onwards.
         *
         * enable this on M7 ONLY, and only after measuring the actual
         * nested/outermost ratio on the target with DWT->CYCCNT. do not
         * enable it blindly: unlockScheduler() is one of the most frequently
         * executed functions of the whole system, and the invariant that a
         * context switch happens only at BASEPRI == 0 rests on it.
         *
         *******************************************************************
         */
        mP_INLINE
        static uint32_t lockGeneric( uint32_t generic )
        {
            uint32_t basepri = __get_BASEPRI();
            __set_BASEPRI_MAX( generic << ( 8 - __NVIC_PRIO_BITS ) );
            //__DSB();              // only for a Cortex-M7 r0p0 or r0p1: enable both,
            //__ISB();              // see THE BARRIERS OF THE CORE above
            __COMPILER_BARRIER();   // from here on every value is read again

            return( basepri );
        }

        mP_INLINE
        static uint32_t lockScheduler()
        {
            uint32_t basepri = __get_BASEPRI();
            __set_BASEPRI_MAX( SLP << ( 8 - __NVIC_PRIO_BITS ) );
            //__DSB();              // only for a Cortex-M7 r0p0 or r0p1: enable both,
            //__ISB();              // see THE BARRIERS OF THE CORE above
            __COMPILER_BARRIER();   // from here on every value is read again

            return( basepri );
        }

            mP_INLINE
            static uint32_t lockSystem()
            {
                uint32_t basepri = __get_BASEPRI();
                __set_BASEPRI_MAX( SHP << ( 8 - __NVIC_PRIO_BITS ) );
                //__DSB();              // only for a Cortex-M7 r0p0 or r0p1: enable both,
                //__ISB();              // see THE BARRIERS OF THE CORE above
                __COMPILER_BARRIER();   // from here on every value is read again

                return( basepri );
            }

                mP_INLINE
                static uint32_t lockCore()
                {
                    uint32_t basepri = __get_BASEPRI();
                    __set_BASEPRI_MAX( CLP << ( 8 - __NVIC_PRIO_BITS ) );
                    //__DSB();              // only for a Cortex-M7 r0p0 or r0p1: enable both,
                    //__ISB();              // see THE BARRIERS OF THE CORE above
                    __COMPILER_BARRIER();   // from here on every value is read again

                    return( basepri );
                }

                    mP_INLINE
                    static uint32_t lockInterrupts()
                    {
                        uint32_t primask = __get_PRIMASK();

                        __disable_irq();
                        __COMPILER_BARRIER();   // from here on every value is read again

                        return( primask );
                    }

                    mP_INLINE
                    static void unlockInterrupts( uint32_t primask )
                    {
                        __COMPILER_BARRIER();   // every store of the locked region is done
                        __set_PRIMASK( primask );
                    #if ( mP_CORTEX_Mx == 7 )
                        __DSB();
                    #endif
                        __ISB();
                        __COMPILER_BARRIER();   // from here on every value is read again
                    }

                mP_INLINE
                static void unlockCore( uint32_t priority )
                {
                    __COMPILER_BARRIER();   // every store of the locked region is done
                    __set_BASEPRI( priority );
                #if ( mP_CORTEX_Mx == 7 )
                    __DSB();
                #endif
                    __ISB();
                    __COMPILER_BARRIER();   // from here on every value is read again
                }

            mP_INLINE
            static void unlockSystem( uint32_t priority )
            {
                __COMPILER_BARRIER();   // every store of the locked region is done
                __set_BASEPRI( priority );
            #if ( mP_CORTEX_Mx == 7 )
                __DSB();
            #endif
                __ISB();
                __COMPILER_BARRIER();   // from here on every value is read again
            }

        mP_INLINE
        static void unlockScheduler( uint32_t priority )
        {
            __COMPILER_BARRIER();   // every store of the locked region is done
            __set_BASEPRI( priority );
        #if ( mP_CORTEX_Mx == 7 )
            __DSB();
        #endif
            __ISB();
            __COMPILER_BARRIER();   // from here on every value is read again
        }

        mP_INLINE
        static void unlockGeneric( uint32_t priority )
        {
            __COMPILER_BARRIER();   // every store of the locked region is done
            __set_BASEPRI( priority );
        #if ( mP_CORTEX_Mx == 7 )
            __DSB();
        #endif
            __ISB();
            __COMPILER_BARRIER();   // from here on every value is read again
        }

};

/**
 * class inline functions
 *******************************************************************************
 */

/**
 * namespace end
 *******************************************************************************
 */
};  // namespace mC
};  // namespace microPlasma

#endif

