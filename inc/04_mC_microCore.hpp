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
 * microPlasma LEVEL 4: mC::microCore
 *
 ******************************************************************************/
#ifndef __mC_microCore_HPP__
#define __mC_microCore_HPP__

/**
 * include files
 *******************************************************************************
 */

/**
 * global macros
 *******************************************************************************
 */
/*
 * Scheduler() is called by PendSV_Handler only. that has pushed r4-r11 onto
 * the stack of the task before and pops those of the next task afterwards, so
 * Scheduler() need not preserve them. IAR can be told so with __task, which
 * takes the push and pop of the registers it uses off every task switch;
 * other compilers preserve them as for any function
 */
#ifdef __ICCARM__
    #define mP_NOSAVE                   __task
#else
    #define mP_NOSAVE
#endif

/**
 * namespace
 *******************************************************************************
 */
namespace microPlasma
{

/**
 * forward declarations
 *******************************************************************************
 */
extern "C" mP_NOSAVE uint32_t  *Scheduler( uint32_t *stack_p );
extern "C" void SysTick_Handler();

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

/*
 * the microCore class
 */
class microCore: public heap
{
    public:
        microCore()
        {
        }

        virtual ~microCore()
        {
        }

    protected:
        static const uint32_t PRIORITIES = 32;

    protected:
        /*
         * microCore control block
         */
        class mccb
        {
            private:
                mC::task              *activeTask_p;
                uint32_t               activePriority;

                uint32_t               readyMask;
                dll::list<mC::task>    readyList[PRIORITIES + 1];

                uint32_t               ticks;
            #if ( mP_ENABLE_TIMESLICE != 0 )
                uint32_t               timeslice;      // remaining ticks of the running slice
            #endif
                mC::timed::list_t      timerList[2];
                mC::timed::list_t     *timerList_p[2];

                mC::task               idleTask;

            public:
                /*
                 * NOTE
                 * the initializer list follows the DECLARATION order, which is
                 * the order the members are really constructed in. taking the
                 * address of idleTask before it is constructed is well defined
                 * - the pointer is only stored here, never dereferenced during
                 * construction.
                 */
                mccb()
                    : activeTask_p  ( &idleTask ),
                      activePriority( PRIORITIES ),
                      readyMask     ( 0 ),
                      ticks         ( 0 ),
                  #if ( mP_ENABLE_TIMESLICE != 0 )
                      timeslice     ( mP_ENABLE_TIMESLICE ),
                  #endif
                      idleTask      ( 0 /* static */ )
                {
                    /*
                     * setup the timerlists
                     */
                    timerList_p[0] = &timerList[0];
                    timerList_p[1] = &timerList[1];
                }

            private:
                mP_INLINE
                mC::timed::list_t *tick( uint32_t& nextTick )
                {

                    if( nextTick = ++ticks; ticks == 0 )
                    {
                        /*
                         * exchange the two timer lists on tick overflow
                         */
                        mC::timed::list_t *swapList_p;

                        swapList_p     = timerList_p[1];
                        timerList_p[1] = timerList_p[0];
                        timerList_p[0] = swapList_p;
                    }

                    return( timerList_p[0] );
                }

                mP_INLINE
                void setReady( mC::task *task_p )
                {
                    readyList[task_p->actualPriority].AddTail( task_p );
                    readyMask |= getPrioritySetMask( task_p->actualPriority );
                }

                mP_INLINE
                void clrReady( mC::task *task_p )
                {

                    if( readyList[task_p->resumePriority].IsEmpty() )
                    {
                        readyMask &= getPriorityClrMask( task_p->resumePriority );
                    }

                }

                /*
                 * NOTE
                 * the idle task uses priority PRIORITIES (= 32), which is
                 * deliberately mapped to mask 0: it must never appear in
                 * readyMask, so that __CLZ( 0 ) == 32 selects it exactly
                 * when nothing else is ready.
                 * this relies on the ARM shift semantics - LSR by 32 yields
                 * 0 - not on the C++ language rules, which leave a shift by
                 * the full operand width undefined. all call sites pass a
                 * runtime value through memory, so the compiler never gets
                 * to fold the expression itself. do NOT "fix" this with a
                 * range check: it would cost a compare in setReady/clrReady,
                 * which are on the hot path of every resume and suspend.
                 */
                mP_INLINE
                static constexpr uint32_t getPrioritySetMask( uint32_t priority )
                {
                    return( 0x80000000u >> priority );
                }

                mP_INLINE
                static constexpr uint32_t getPriorityClrMask( uint32_t priority )
                {
                    return( (uint32_t) ~( 0x80000000u >> priority ) );
                }

            friend class      microCore;
            friend mP_NOSAVE uint32_t  *microPlasma::Scheduler( uint32_t *stack_p );
            friend void microPlasma::SysTick_Handler();
        };

    private:
        static mccb *initialize()
        {
            /*
             * disable all interrupts until the core is started
             */
            __disable_irq();

            /*
             * setup NVIC priority grouping,
             * this setting shall not be changed anymore
             */
            NVIC_SetPriorityGrouping( 0 );

            /*
             * instantiate the microCore control block
             */
            mccb *mccb_p = (mccb *) staticalloc( sizeof( mccb ) );
            new ( mccb_p ) mccb();

            return( mccb_p );
        }

    protected:
        static mccb *_mccb_p;

    protected:
        [[noreturn]] static void run()
        {
        #if ( mP_CORTEX_Mx >= 4 )
            const uint32_t FPU_ENABLE_BITS      = ( 0xfu << 20 );
            const uint32_t FPU_ASPEN_LSPEN_BITS = ( 0x3u << 30 );
        #endif

            /*
             * set the priorities of the SysTick, PendSV & SVC interrupts
             */
            NVIC_SetPriority( PendSV_IRQn,  NVIC_EncodePriority( NVIC_GetPriorityGrouping(), lock::SLP, 0 ) );
            NVIC_SetPriority( SysTick_IRQn, NVIC_EncodePriority( NVIC_GetPriorityGrouping(), lock::SHP, 0 ) );
            NVIC_SetPriority( SVCall_IRQn,  0 );    // highest priority to make sure it is called immediately

            /*
             * enbale FPU & lazy save for CORTEX M4 and above
             */
        #if ( mP_CORTEX_Mx >= 4 )
            SCB->CPACR |= FPU_ENABLE_BITS;

            /*
             * ARM requires both barriers between enabling CP10/CP11 and the
             * first access to an fpu register - FPCCR below is one
             */
            __DSB();
            __ISB();

            FPU->FPCCR |= FPU_ASPEN_LSPEN_BITS;
        #endif

            /*
             * configure the SysTick timer & interrupt
             * the timer will finally be enabled in the idle task
             *
             * NOTE
             * in tickless mode SysTick belongs to the USER, not to microPlasma:
             * run() is called from mP::kernel::Run() and therefore from the
             * application, which may well have configured SysTick beforehand.
             * nothing in here may touch it - not even the disabling write
             */
        #if ( mP_TICKLESS_MODE == 0 )
            uint32_t ticks = SystemCoreClock / mP_TICKS_PER_SECOND;

            /*
             * if the tick value fits into a 24 bit number, select HCLK as SysTick clocksource,
             * otherwise select HCLK / 8 as SysTick clocksource
             */
            SysTick->CTRL = 0;      // disable SysTick first

            if( ticks <= ( 0x1 << 24 ) )
            {
                SysTick->LOAD = ticks - 1;
                SysTick->VAL  = 0;
                SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk |
                                SysTick_CTRL_TICKINT_Msk;
            }
            else
            {
                ticks        /= 8;
                SysTick->LOAD = ticks - 1;
                SysTick->VAL  = 0;
                SysTick->CTRL = SysTick_CTRL_TICKINT_Msk;
            }

            /*
             * NOTE
             * SYSTICK is enabled in idle task
             */
        #endif

            /*
             * setup the first task which must be the idle task
             * the idle task is created in mP::kernel::Run().
             *
             * NOTE
             * both, activeTask_p & activePriority, have been initialy set in the mccb constructor,
             * therefore this is done for sanity only
             */
            _mccb_p->activeTask_p   = &_mccb_p->idleTask;
            _mccb_p->activePriority = PRIORITIES;

            /*
             * prepare the process stack pointer, but do not activate it
             */
            __set_PSP( (uint32_t) (_mccb_p->activeTask_p)->stackPointer_p );

            /*
             * reset the master stack pointer & control register
             */
            uint32_t *vtor_p = (uint32_t *) SCB->VTOR;
            __set_MSP( vtor_p[0] );
            __set_CONTROL( 0 );
            __ISB();

            /*
             * explicitly clear the PendSV pending bit: it will be reactivated in the idle task
             */
            clearScheduler();

            /*
             * finally enable all interrupts
             */
        #ifndef __CC_ARM
            asm volatile ( "cpsie f" );
            asm volatile ( "cpsie i" );
        #else
            __asm
            {
                cpsie f
                cpsie i
            }
        #endif

            /*
             * invoke SVC interrupt to start the idle task
             */
        #ifndef __CC_ARM
            asm volatile ( "svc 0" );
        #else
            __asm
            {
                svc 0
            }
        #endif

            /*
             * shall never get here, but satisfies the [[noreturn]] attribute
             */
            while( true ) { }
        }

        static void executeTick()
        {
            LockCore()
            {
                /*
                 * resume all tasks with an expired timeout
                 */
                uint32_t               ticks;
                mC::timed::list_t     *timerList_p = _mccb_p->tick( ticks );
            #if ( mP_ENABLE_TIMESLICE == 0 )
                uint32_t               schedule    = 0;
            #else
                /*
                 * NOTE
                 * only TEST whether a second task of this priority is ready.
                 * the rotation itself belongs to Scheduler(), which rotates
                 * AFTER picking the head - so while a task runs, the head
                 * already points at its successor.
                 * the slice is only counted down while there IS somebody to
                 * switch to, and Scheduler() reloads it on EVERY context
                 * switch - so a task that blocks and comes back gets a full
                 * slice instead of the remainder of a foreign one.
                 */
                dll::list<mC::task>&   readyList   = _mccb_p->readyList[_mccb_p->activePriority];
                mC::task              *head_p      = readyList.GetHead();
                uint32_t               schedule    = 0;

                /*
                 * NOTE
                 * the decrement needs no guard against 0: reaching 0 always sets
                 * schedule, schedule always reaches invokeScheduler(), and
                 * Scheduler() reloads the slice unconditionally. should PendSV be
                 * delayed past the next tick, the wrap to UINT32_MAX is therefore
                 * overwritten by the switch that is already pending
                 */
                if( ( head_p != nullptr ) && ( readyList.GetNext( head_p ) != nullptr ) )
                {

                    if( --_mccb_p->timeslice == 0 )
                    {
                        schedule = 1;
                    }

                }
            #endif

                for( mC::task *task_p = timerList_p->GetHead(); ( task_p != nullptr ) && ( task_p->timeout == ticks );
                               task_p = timerList_p->GetHead() )
                {
                    /*
                     * NOTE
                     * the use of the '|=' operator is intended
                     * it is used as a substitute for the '||' operator
                     * when all conditions must be evaluated
                     */
                    schedule |= resumeTask( task_p, mT::result::TIMEOUT );
                }

                /*
                 * invoke the scheduler if necessary
                 */
                if( schedule )
                {
                    invokeScheduler();
                }

            }
            UnlockCore();
        }

        mP_INLINE
        static void enableTick()
        {
            LockCore()
            {
                SysTick->CTRL |= SysTick_CTRL_ENABLE_Msk;
            }
            UnlockCore();
        }

        mP_INLINE
        static void disableTick()
        {
            LockCore()
            {
                SysTick->CTRL &= ~SysTick_CTRL_ENABLE_Msk;
            }
            UnlockCore();
        }

        mP_INLINE
        static mC::task *activeTask()
        {
            return( _mccb_p->activeTask_p );
        }

        mP_INLINE
        static uint32_t activePriority()
        {
            return( _mccb_p->activePriority );
        }

        mP_INLINE
        static mC::task *idleTask()
        {
            return( &_mccb_p->idleTask );
        }

        /*
         * NOTE
         * ticks is written by the SysTick handler and is NOT volatile. every
         * access inside microPlasma sits in a LockXxx() block, whose
         * __COMPILER_BARRIER() makes the compiler read the value again there,
         * see 00_mC_lock.hpp.
         * do NOT build a lock free busy wait on it - the compiler may hoist
         * the load out of such a loop.
         */
        mP_INLINE
        static uint32_t getTicks()
        {
            return( _mccb_p->ticks );
        }

        mP_INLINE
        static void invokeScheduler()
        {
            /*
             * set the PendSV bit in the ICSR register
             */
            SCB->ICSR = SCB_ICSR_PENDSVSET_Msk;
            //__ISB();  // not needed since invokeScheduler is always called within a lock
        }

        mP_INLINE
        static void clearScheduler()
        {
            /*
             * set the PendSV bit in the ICSR register
             */
            SCB->ICSR = SCB_ICSR_PENDSVCLR_Msk;
        }

        static uint32_t suspendTask( mC::task *task_p, mT::state newState = mT::state::SUSPENDED )
        {
            LockCore()
            {
                task_p->mC::timed::remove();
                task_p->mC::task::remove();

                _mccb_p->clrReady( task_p );
            }
            UnlockCore();

            task_p->state = newState;

            return( (uint32_t) ( task_p == _mccb_p->activeTask_p ) );
        }

        static uint32_t resumeTask( mC::task *task_p, mT::result newResult = mT::result::OK )
        {
            LockCore()
            {
                task_p->mC::timed::remove();
                task_p->mC::task::remove();

                _mccb_p->setReady( task_p );
            }
            UnlockCore();

            task_p->resumePriority = task_p->actualPriority;
            task_p->state          = mT::state::READY;
            task_p->result         = newResult;

            return( (uint32_t) ( task_p->resumePriority < _mccb_p->activePriority ) );
        }

        static void yieldTask()
        {
            LockCore()
            {
                mC::task            *task_p      = _mccb_p->activeTask_p;
                dll::list<mC::task> *readyList_p = task_p->list();

                if( task_p = readyList_p->GetNext( task_p, task_p ); task_p != nullptr )
                {
                    readyList_p->SetHead( task_p );
                    invokeScheduler();
                }

            }
            UnlockCore();
        }

        /*
         * NOTE
         * This function is not fully race-free with respect to external
         * priority changes (setTaskPriority, inheritTaskPriority) on the
         * same task during the scheduling window between the two lock
         * blocks. If another task changes this task's priority in that
         * window, the restore in the second block overwrites the external
         * change in actualPriority.
         *
         * However, masterPriority always reflects the external change and
         * the next restoreTaskPriority() call (triggered by any subsequent
         * sync operation) brings actualPriority back in sync with
         * masterPriority. The external change is therefore only delayed
         * until the next sync point, never lost.
         *
         * This is considered acceptable: adding full race protection would
         * require extra state and runtime cost for a scenario that is
         * extremely unlikely in practice, and the eventual consistency is
         * sufficient for all known use cases of deferTask.
         */
        static void deferTask( uint32_t deferPriority = PRIORITIES - 1 )
        {
            mC::task *task_p = _mccb_p->activeTask_p;

            if( deferPriority > PRIORITIES - 1 )
            {
                deferPriority = PRIORITIES - 1;
            }

            LockSystem()
            {
                task_p->actualPriority = deferPriority;
                deferPriority          = task_p->resumePriority;

                suspendresumeTask( task_p );
                invokeScheduler();
            }
            UnlockSystem();

            /*
             * scheduling happens here
             */

            LockSystem()
            {
                task_p->actualPriority = deferPriority;

                suspendresumeTask( task_p );
                invokeScheduler();
            }
            UnlockSystem();
        }

        static uint32_t deleteTask( mC::task *task_p )
        {
            return( suspendTask( task_p, mT::state::DELETED ) );
        }

        /*
         * WARNING
         * functions below MUST be called under system lock (minimum)
         ***************************************************************************************
         */
        static uint32_t resumeTask( dll::list<mC::task>& list, mT::result newResult = mT::result::OK )
        {
            uint32_t schedule = 0;

            if( task *task_p = list.GetHead(); task_p != nullptr )
            {
                schedule = resumeTask( task_p, newResult );
            }

            return( schedule );
        }

        static uint32_t resumeTasklist( dll::list<mC::task>& list, mT::result newResult = mT::result::OK )
        {
            uint32_t schedule = 0;

            for( task *task_p = list.GetHead(); task_p != nullptr; task_p = list.GetHead() )
            {
                /*
                 * NOTE
                 * the use of the '|=' operator is intended
                 * it is used as a substitute for the '||' operator
                 * when all conditions must be evaluated
                 */
                schedule |= resumeTask( task_p, newResult );
            }

            return( schedule );
        }

        static uint32_t resumePartialTasklist( dll::list<mC::task>& list, uint32_t cnt, mT::result newResult = mT::result::OK )
        {
            uint32_t schedule = 0;
            task    *task_p;

            while( cnt != 0 )
            {

                if( task_p = list.GetHead(); task_p == nullptr )
                {
                    break;
                }

                schedule |= resumeTask( task_p, newResult );
                cnt      -= 1;
            }

            return( schedule );
        }

        /*
         * the same three, taking the component instead of its pending list.
         * they wake exactly as before and then tell the component's watchers,
         * if it has any - see 02_mC_component.hpp. only the pendingList side;
         * senderList/pushList keep calling the list variants above
         */
        static uint32_t resumeTask( mC::component& c, mT::result newResult = mT::result::OK )
        {
            uint32_t schedule = resumeTask( c.pendingList, newResult );
            notifyWatch( c, newResult );
            return( schedule );
        }

        static uint32_t resumeTasklist( mC::component& c, mT::result newResult = mT::result::OK )
        {
            uint32_t schedule = resumeTasklist( c.pendingList, newResult );
            notifyWatch( c, newResult );
            return( schedule );
        }

        static uint32_t resumePartialTasklist( mC::component& c, uint32_t cnt, mT::result newResult = mT::result::OK )
        {
            uint32_t schedule = resumePartialTasklist( c.pendingList, cnt, newResult );
            notifyWatch( c, newResult );
            return( schedule );
        }

        static void notifyWatch( [[maybe_unused]] mC::component& c, [[maybe_unused]] mT::result result )
        {
        #if ( mP_SUPPORT_SELECT != 0 )
            watch *w = c.watch_p;

            while( w != nullptr )
            {
                /*
                 * the last wake result; DELETED is the last word and sticks
                 * (the component's dispose() forgets its watchers right after,
                 * source_p stays behind as an identity). ABORT is an event:
                 * counted here, every waiter compares with its own snapshot
                 */
                if( w->result != mT::result::DELETED )
                {
                    w->result = result;
                }

                if( result == mT::result::ABORT )
                {
                    ++w->aborts;
                }

                w->kick( result );

            #if ( mP_SUPPORT_SELECT >= 2 )
                w = w->next_p;                  // every selector watching this component
            #else
                w = nullptr;                    // there is only the one
            #endif
            }
        #endif
        }

        static uint32_t delayTask( mC::task *task_p, uint32_t timeout, mT::state newState = mT::state::DELAYED )
        {
            uint32_t schedule = suspendTask( task_p, newState );

            /*
             * NOTE:
             * timeout must not be 0 at this point
             */
            if( timeout != mT::timeout::INFINITE )
            {
                timeout += _mccb_p->ticks;
                delayObject( task_p, timeout );
            }

            return( schedule );
        }

        static uint32_t delayTaskUntil( mC::task *task_p, uint32_t waketime, mT::state newState = mT::state::DELAYED )
        {
            uint32_t schedule = suspendTask( task_p, newState );

            delayObject( task_p, waketime );

            return( schedule );
        }

        static void insertByPriority( dll::list<mC::task>& list, mC::task *task_p )
        {
            mC::task *after_p;

            for( after_p = list.GetHead(); ( after_p != nullptr ) && ( after_p->actualPriority <= task_p->actualPriority );
                 after_p = list.GetNext( after_p ) )
            {
            }

            if( after_p == nullptr )
            {
                list.AddTail( task_p );
            }
            else
            {
                list.InsertBefore( after_p, task_p );
            }

        }

        static mC::task *removeByPriority( dll::list<mC::task>& list )
        {
            mC::task *high_p = list.GetHead();

            if( high_p != nullptr )
            {

                for( mC::task *task_p = list.GetNext( high_p ); task_p != nullptr; task_p = list.GetNext( task_p ) )
                {

                    if( high_p->actualPriority > task_p->actualPriority )
                    {
                        high_p = task_p;
                    }

                }

                list.Remove( high_p );
            }

            return( high_p );
        }

        static uint32_t setTaskPriority( mC::task *task_p, uint32_t newPriority )
        {
            uint32_t schedule = 0;

            task_p->actualPriority =
            task_p->masterPriority = newPriority;

            if( task_p->state <= mT::state::ACTIVE )
            {
                schedule = suspendresumeTask( task_p );
            }

            return( schedule );
        }

        static uint32_t getTaskPriority( mC::task *task_p )
        {
            return( task_p->masterPriority );
        }

        static uint32_t inheritTaskPriority( mC::task *child_p, mC::task *parent_p )
        {
            uint32_t schedule = 0;

            child_p->actualPriority = parent_p->actualPriority;

            if( child_p->state <= mT::state::ACTIVE )
            {
                schedule = suspendresumeTask( child_p );
            }

            return( schedule );
        }

        static uint32_t restoreTaskPriority( mC::task *task_p )
        {
            uint32_t schedule = 0;

            if( task_p->actualPriority != task_p->masterPriority )
            {
                task_p->actualPriority  = task_p->masterPriority;

                if( task_p->state <= mT::state::ACTIVE )
                {
                    schedule = suspendresumeTask( task_p );
                }

            }

            return( schedule );
        }

        static uint32_t getFreeStack( [[maybe_unused]] mC::task *task_p )
        {
        #if ( mP_ENABLE_STACK_ANALYSIS == 0 )
            return( 0 );
        #else
            if( uint32_t *stackMemory_p = task_p->stackMemory_p; stackMemory_p != nullptr )
            {
                int32_t size      = (int32_t) mC::heap::memsize( stackMemory_p ) / sizeof( uint32_t );
                int32_t freeStack = size / 2;
                int32_t adder     = freeStack;

                while( adder != 0 )
                {
                    adder >>= 1;    // /= 2

                    if( stackMemory_p[freeStack] == 0xdeadbeef )
                    {
                        freeStack += adder;
                    }
                    else
                    {
                        freeStack -= adder;
                    }

                }

                while( ( freeStack >= 0 ) && ( stackMemory_p[freeStack] != 0xdeadbeef ) )
                {
                    --freeStack;
                }

                while( ( freeStack <  0 ) || ( stackMemory_p[freeStack] == 0xdeadbeef ) )
                {
                    ++freeStack;
                }

                return( freeStack );
            }

            return( 0 );
        #endif
        }

    private:
        static void delayObject( task *task_p, uint32_t timeout )
        {
            mC::timed::list_t *timerList_p = _mccb_p->timerList_p[_mccb_p->ticks < timeout ? 0 : 1];

            /*
             * set the task's timeout value
             */
            task_p->timeout = timeout;

            /*
             * core lock is mandatory since any interrupt handler may remove tasks from the timer list(s) while this function is running
             */
            LockCore()
            {
                /*
                 * find the correct position in the timer list
                 */
                task *node_p;

                for( node_p = timerList_p->GetHead(); ( node_p != nullptr ) && ( node_p->timeout < timeout );
                     node_p = timerList_p->GetNext( node_p ) )
                {
                }

                /*
                 * insert the task into the timer list
                 */
                if( node_p == nullptr )
                {
                    timerList_p->AddTail( task_p );
                }
                else
                {
                    timerList_p->InsertBefore( node_p, task_p );
                }

            }
            UnlockCore();

        }

        static uint32_t suspendresumeTask( mC::task *task_p )
        {
            LockCore()
            {
                /*
                 * suspend & resume task
                 */
                task_p->mC::timed::remove();
                task_p->mC::task::remove();

                _mccb_p->clrReady( task_p );
                _mccb_p->setReady( task_p );
            }
            UnlockCore();

            task_p->resumePriority = task_p->actualPriority;
            task_p->state          = mT::state::READY;

            return( (uint32_t) ( ( task_p                 == _mccb_p->activeTask_p   ) ||
                                 ( task_p->resumePriority <  _mccb_p->activePriority ) ) );
        }

    friend mP_NOSAVE uint32_t  *microPlasma::Scheduler( uint32_t *stack_p );
    friend void microPlasma::SysTick_Handler();
};

/**
 * class inline functions
 *******************************************************************************
 */
inline microCore::mccb *microCore::_mccb_p = microCore::initialize();

/**
 * namespace end
 *******************************************************************************
 */
};  // namespace mC
};  // namespace microPlasma

#endif

