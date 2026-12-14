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
 * microPlasma LEVEL 6: mP::timer
 *
 ******************************************************************************/
#ifndef __mP_timer_HPP__
#define __mP_timer_HPP__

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
namespace mP
{
/**
 * forward declarations
 *******************************************************************************
 */
class kernel;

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
 * timer - a task with a period
 *
 * a timer IS a task: own stack, own priority, preemptable like any other.
 * that is what allows a timer callback to block.
 *
 * the API comes in two halves, and using the wrong one hangs:
 *   from ANOTHER task     Start( t ), Stop( t ), Dispose( t ), SetPeriod( t, n ), ...
 *   from the OWN callback StopSelf(), SetOwnPeriod( n ), SetOwnPriority( p ), ...
 *
 * only Start(), Stop() and Dispose() take the timer internal lock. calling one
 * of those on your OWN timer from inside its callback deadlocks that timer
 * permanently - use the Self / Own forms.
 *
 * there is deliberately no DisposeSelf(): StopSelf() ends the loop AFTER the
 * callback returns and suspends the task with its stack intact, whereas a
 * self-dispose would have to free the stack it is running on.
 *
 * Start( t, START_EXPIRED ) runs the callback immediately instead of waiting
 * one period first.
 *
 * NOTE
 * where one form of Start() takes a uint32_t and another one a pointer in the
 * same place, the other one is a template that takes only a pointer to a
 * timer. so a number - 0 too, which would also be a null pointer constant -
 * goes to the uint32_t form: t.Start( 0 ) starts the timer with no delay
 */
class timer final: public object<mC::task>
{
    private:
        using Self = timer;
        using Core = mC::task;

    public:
        using worker_t = Core::timer_t;

    public:
        static const uint32_t START_EXPIRED = mT::timeout::INFINITE;

    public:
        /*
         * creates a timer without a callback; it is set up with operator ().
         */
        timer( mT::create create = mT::create::NONE ): object<Core>( create | mC::create::timer )
        {
        }

        /*
         * creates a timer that calls worker() every period ticks, in a task of its own
         * with the default priority (mP_DEFAULT_TASK_PRIORITY) and stack
         * (mP_DEFAULT_STACK_SIZE). the timer is created stopped: Start() starts it.
         * with create::TIMER_ONE_SHOT it calls worker() once per Start().
         *
         * the callback may block - the timer is a task. a priority of 32 or more, or a
         * stack below mP_MINIMUM_STACK_SIZE, creates nothing.
         */
        timer( worker_t worker, uint32_t period, mT::create create = mT::create::NONE ): object<Core>( create | mC::create::timer )
        {
            operator () ( std::move( worker ), mP_DEFAULT_TASK_PRIORITY, mP_DEFAULT_STACK_SIZE, period );
        }

        /*
         * as timer( worker, period, create ), with the priority given.
         */
        timer( worker_t worker, uint32_t priority, uint32_t period, mT::create create = mT::create::NONE ): object<Core>( create | mC::create::timer )
        {
            operator () ( std::move( worker ), priority, mP_DEFAULT_STACK_SIZE, period );
        }

        /*
         * as timer( worker, period, create ), with priority and stack size (32-bit
         * words) given.
         */
        timer( worker_t worker, uint32_t priority, size_t stackSize, uint32_t period, mT::create create = mT::create::NONE ): object<Core>( create | mC::create::timer )
        {
            operator () ( std::move( worker ), priority, stackSize, period );
        }

        timer( const timer& other ): object<Core>( other )
        {
        }

        timer( timer&& other ): timer( other )
        {
        }

        ~timer()
        {
            object<Core>::release();
        }

        /*
         * copy-and-swap idiom for handle assignment
         */
        mP_COPY_SWAP( Self, Core )

    public:
        /*
         * sets the timer up anew, as the constructor does: ends what it ran before and
         * leaves it stopped. false and no change for a priority of 32 or more or a
         * stack below mP_MINIMUM_STACK_SIZE.
         */
        bool operator () ( worker_t worker, uint32_t period )
        {
            return( operator () ( std::move( worker ), mP_DEFAULT_TASK_PRIORITY, mP_DEFAULT_STACK_SIZE, period ) );
        }

        /*
         * as operator () ( worker, period ), with the priority given.
         */
        bool operator () ( worker_t worker, uint32_t priority, uint32_t period )
        {
            return( operator () ( std::move( worker ), priority, mP_DEFAULT_STACK_SIZE, period ) );
        }

        /*
         * as operator () ( worker, period ), with priority and stack size given.
         */
        bool operator () ( worker_t worker, uint32_t priority, size_t stackSize, uint32_t period )
        {

            if( ( priority  >= PRIORITIES            ) ||
                ( stackSize <  mP_MINIMUM_STACK_SIZE ) )
            {
                return( false );
            }

            /*
             * call internal task creation
             */
            createTimer( std::move( worker ), priority, stackSize, period );

            return( true );
        }

        /*
         * stops the timer, as Stop( timer_p ). not from its own callback.
         */
        bool Stop()
        {
            return( Stop( this ) );
        }

        /*
         * starts the timer, as Start( timer_p, delay ). not from its own callback.
         */
        void Start( uint32_t delay = 0 )
        {
            Start( this, delay );
        }

        /*
         * true when the timer repeats, false for a one shot timer.
         */
        bool GetAutoReload()
        {
            return( GetAutoReload( this ) );
        }

        /*
         * makes the timer repeat (true) or a one shot timer (false), from the next
         * callback on.
         */
        void SetAutoReload( bool autoReload )
        {
            SetAutoReload( this, autoReload );
        }

        /*
         * the period of the timer in ticks.
         */
        uint32_t GetPeriod()
        {
            return( GetPeriod( this ) );
        }

        /*
         * sets the period in ticks; it applies from the next period on.
         */
        void SetPeriod( uint32_t period )
        {
            SetPeriod( this, period );
        }

        /*
         * the priority of the timer's task, 0 to 31.
         */
        uint32_t GetPriority()
        {
            return( GetPriority( this ) );
        }

        /*
         * the least free stack the timer has had so far, in 32-bit words; 0 with
         * mP_ENABLE_STACK_ANALYSIS 0.
         */
        size_t GetFreeStack()
        {
            return( GetFreeStack( this ) );
        }

        /*
         * gives the timer's task a new priority, 0 to 31. false and no change for 32 or
         * more.
         */
        bool SetPriority( uint32_t newPriority )
        {
            return( SetPriority( this, newPriority ) );
        }

        /*
         * true while the timer runs, false once it is stopped.
         */
        bool IsStarted()
        {
            return( IsStarted( this ) );
        }

        /*
         * ends the timer, as Dispose( timer_p ). not from its own callback.
         */
        void Dispose()
        {
            Dispose( this );
        }

    private:
        /*
         * internal private task creation function which omits parameter checking
         */
        void createTimer( worker_t worker, uint32_t priority, size_t stackSize, uint32_t period )
        {
            mC::task *tcb_p  = this->_ocb_p;

            retain( tcb_p ); LockSystem()
            {
                /*
                 * delete the timer in case it is still active
                 */
                if( tcb_p->state != mT::state::DELETED )
                {
                    /*
                     * delete the task
                     */
                    deleteTask( tcb_p );
                }

                /*
                 * allocate stack memory
                 */
                tcb_p->createStack( stackSize );

                /*
                 * setup initial values
                 */
                tcb_p->state          = mT::state::SUSPENDED;
                tcb_p->result         = mT::result::OK;
                //tcb_p->resumePriority =
                tcb_p->actualPriority =
                tcb_p->masterPriority = priority;
                tcb_p->timerPeriod    = period;
                tcb_p->stopped        = true;

                /*
                 * save the worker
                 */
                tcb_p->timer = std::move( worker );
            }
            UnlockSystem(); release( tcb_p );
        }

        /*
         * only the kernel is allowed to call the private functions
         * this way the user is forced to create tasks with higher
         * priorities than the idle task
         */
        friend class mP::kernel;

    public:
        /*
         * stops the timer: no further callback. a callback that is running is first
         * allowed to finish - Stop() waits for it. returns true when the timer stands.
         *
         * only from another task: called from the timer's own callback it waits for
         * itself for ever. the callback uses StopSelf().
         */
        static bool Stop( Self *timer_p )
        {
            mC::task *tcb_p = timer_p->_ocb_p;

            retain( tcb_p ); LockSystem()
            {
                /*
                 * deleted/suspended timers cannot be stopped
                 */
                if( ( tcb_p->state != mT::state::DELETED   ) &&
                    ( tcb_p->state != mT::state::SUSPENDED ) )
                {
                    /*
                     * suspend the task
                     */
                    if( suspendTask( tcb_p ) )
                    {
                        invokeScheduler();
                    }

                    /*
                     * set stopped flag
                     */
                    tcb_p->stopped = true;
                }

            }
            UnlockSystem(); release( tcb_p );

            return( tcb_p->stopped );
        }

        /*
         * as Stop( &aTimer ).
         */
        static bool Stop( Self& aTimer )
        {
            return( Stop( &aTimer ) );
        }

        /*
         * for the timer's own callback: the timer stops once the callback has returned.
         */
        static void StopSelf()
        {
            mC::task *activeTask_p = activeTask();

            LockScheduler()
            {
                activeTask_p->stopped = true;
            }
            UnlockScheduler();
        }

        /*
         * starts the timer, or starts it anew if it runs: the first callback comes one
         * period from now, or delay + period from now. delay START_EXPIRED calls the
         * callback at once and then once each period. a callback that is running is
         * first allowed to finish. a timer without a callback is not started.
         *
         * only from another task: called from the timer's own callback it waits for
         * itself for ever.
         */
        template<typename P, typename std::enable_if<std::is_convertible<P *, Self *>::value, void>::type* = nullptr>
        static void Start( P *timer_p, uint32_t delay = 0 )
        {
            mC::task *tcb_p = timer_p->_ocb_p;

            /*
             * restart timer
             */
            retain( tcb_p ); LockSystem()
            {
                /*
                 * do not start deleted timer
                 */
                if( tcb_p->state != mT::state::DELETED )
                {
                    /*
                     * stop the timer first
                     */
                    if( tcb_p->state != mT::state::SUSPENDED )
                    {
                        suspendTask( tcb_p );
                    }

                    /*
                     * reset stopped flag
                     */
                    tcb_p->stopped = false;

                    /*
                     * create a fresh stack, the task will start from the beginning
                     * NOTE:
                     * the stack has already been allocated beforehand
                     */
                    tcb_p->initStack( (uint32_t) tcb_p, (uint32_t) &timerEntry, delay );

                    /*
                     * resume the task
                     */
                    if( resumeTask( tcb_p ) )
                    {
                        invokeScheduler();
                    }

                }

            }
            UnlockSystem(); release( tcb_p );
        }

        /*
         * as Start( &aTimer ).
         */
        static void Start( Self& aTimer )
        {
            Start( &aTimer );
        }

        /*
         * as Start( &aTimer, delay ).
         */
        static void Start( Self& aTimer, uint32_t delay )
        {
            Start( &aTimer, delay );
        }

        /*
         * as timer_p->GetAutoReload().
         */
        static bool GetAutoReload( Self *timer_p )
        {
            mC::task *tcb_p = timer_p->_ocb_p;

            return( ( tcb_p->create & mT::create::TIMER_ONE_SHOT ) == 0 );
        }

        /*
         * as aTimer.GetAutoReload().
         */
        static bool GetAutoReload( Self& aTimer )
        {
            return( GetAutoReload( &aTimer ) );
        }

        /*
         * for the timer's own callback: GetAutoReload() of its timer.
         */
        static bool GetOwnAutoReload()
        {
            return( ( activeTask()->create & mT::create::TIMER_ONE_SHOT ) == 0 );
        }

        /*
         * as timer_p->SetAutoReload( autoReload ).
         */
        static void SetAutoReload( Self *timer_p, bool autoReload )
        {
            mC::task *tcb_p = timer_p->_ocb_p;

            LockScheduler()
            {

                if( autoReload )
                {
                    tcb_p->create -= mT::create::TIMER_ONE_SHOT;
                }
                else
                {
                    tcb_p->create += mT::create::TIMER_ONE_SHOT;
                }

            }
            UnlockScheduler();
        }

        /*
         * as aTimer.SetAutoReload( autoReload ).
         */
        static void SetAutoReload( Self& aTimer, bool autoReload )
        {
            SetAutoReload( &aTimer, autoReload );
        }

        /*
         * for the timer's own callback: SetAutoReload() of its timer.
         */
        static void SetOwnAutoReload( bool autoReload )
        {
            mC::task *activeTask_p = activeTask();

            LockScheduler()
            {

                if( autoReload )
                {
                    activeTask_p->create -= mT::create::TIMER_ONE_SHOT;
                }
                else
                {
                    activeTask_p->create += mT::create::TIMER_ONE_SHOT;
                }

            }
            UnlockScheduler();
        }

        /*
         * as timer_p->GetPeriod().
         */
        static uint32_t GetPeriod( Self *timer_p )
        {
            return( (timer_p->_ocb_p)->timerPeriod );
        }

        /*
         * as aTimer.GetPeriod().
         */
        static uint32_t GetPeriod( Self& aTimer )
        {
            return( GetPeriod( &aTimer ) );
        }

        /*
         * for the timer's own callback: GetPeriod() of its timer.
         */
        static uint32_t GetOwnPeriod()
        {
            return( activeTask()->timerPeriod );
        }

        /*
         * as timer_p->SetPeriod( period ).
         */
        static void SetPeriod( Self *timer_p, uint32_t period )
        {
            mC::task *tcb_p = timer_p->_ocb_p;

            LockScheduler()
            {
                tcb_p->timerPeriod = period;
            }
            UnlockScheduler();
        }

        /*
         * as aTimer.SetPeriod( period ).
         */
        static void SetPeriod( Self& aTimer, uint32_t period )
        {
            SetPeriod( &aTimer, period );
        }

        /*
         * for the timer's own callback: SetPeriod() of its timer.
         */
        static void SetOwnPeriod( uint32_t period )
        {
            mC::task *activeTask_p = activeTask();

            LockScheduler()
            {
                activeTask_p->timerPeriod = period;
            }
            UnlockScheduler();
        }

        /*
         * as timer_p->GetPriority().
         */
        static uint32_t GetPriority( Self *timer_p )
        {
            return( getTaskPriority( timer_p->_ocb_p ) );
        }

        /*
         * as aTimer.GetPriority().
         */
        static uint32_t GetPriority( Self& aTimer )
        {
            return( GetPriority( &aTimer ) );
        }

        /*
         * for the timer's own callback: GetPriority() of its timer.
         */
        static uint32_t GetOwnPriority()
        {
            return( getTaskPriority( activeTask() ) );
        }

        /*
         * as timer_p->GetFreeStack().
         */
        /*
         * NOTE
         * the stack is filled with the analysis pattern ONCE, when the timer is
         * created - not on every Start(). the watermark therefore spans every
         * invocation of the callback, which is what one wants to know
         */
        static size_t GetFreeStack( Self *timer_p )
        {
            return( getFreeStack( timer_p->_ocb_p ) );
        }

        /*
         * as aTimer.GetFreeStack().
         */
        static size_t GetFreeStack( Self& aTimer )
        {
            return( GetFreeStack( &aTimer ) );
        }

        /*
         * for the timer's own callback: GetFreeStack() of its timer.
         */
        static size_t GetOwnFreeStack()
        {
            return( getFreeStack( activeTask() ) );
        }

        /*
         * as timer_p->SetPriority( newPriority ).
         */
        static bool SetPriority( Self *timer_p, uint32_t newPriority )
        {

            if( newPriority >= PRIORITIES )
            {
                return( false );
            }

            mC::task *tcb_p = timer_p->_ocb_p;

            uint32_t handle = tcb_p->enterCriticalSection();
            {

                if( setTaskPriority( tcb_p, newPriority ) )
                {
                    invokeScheduler();
                }

            }
            tcb_p->leaveCriticalSection( handle );

            return( true );
        }

        /*
         * as aTimer.SetPriority( newPriority ).
         */
        static bool SetPriority( Self& aTimer, uint32_t newPriority )
        {
            return( SetPriority( &aTimer, newPriority ) );
        }

        /*
         * for the timer's own callback: SetPriority() of its timer.
         */
        static bool SetOwnPriority( uint32_t newPriority )
        {

            if( newPriority >= PRIORITIES )
            {
                return( false );
            }

            mC::task *activeTask_p = activeTask();

            uint32_t handle = activeTask_p->enterCriticalSection();
            {
                setTaskPriority( activeTask_p, newPriority );
                invokeScheduler();
            }
            activeTask_p->leaveCriticalSection( handle );

            return( true );
        }

        /*
         * as timer_p->IsStarted().
         */
        static bool IsStarted( Self *timer_p )
        {
            return( !(timer_p->_ocb_p)->stopped );
        }

        /*
         * as aTimer.IsStarted().
         */
        static bool IsStarted( Self& aTimer )
        {
            return( IsStarted( &aTimer ) );
        }

        /*
         * ends the timer and gives its stack back; a callback that is running is first
         * allowed to finish. the timer has to be set up anew with operator () before
         * it can start again.
         *
         * only from another task - there is no DisposeSelf(); the callback uses
         * StopSelf().
         */
        static void Dispose( Self *timer_p )
        {
            mC::task *tcb_p   = timer_p->_ocb_p;
            bool      deleted = false;

            retain( tcb_p ); LockSystem()
            {
                /*
                 * deleted tasks cannot be deleted
                 */
                if( tcb_p->state != mT::state::DELETED )
                {
                    /*
                     * delete the task & resume all tasks waiting for this task to finish
                     *
                     * NOTE
                     * the use of the '|' operator is intended
                     * it is used as a substitute for the '||' operator
                     * because all conditions must be evaluated
                     */
                    if( deleteTask( tcb_p ) |
                        resumeTasklist( tcb_p->waitingList ) )
                    {
                        invokeScheduler();
                    }

                    /*
                     * delete the stack pointer
                     */
                    if( tcb_p->stackMemory_p != nullptr )
                    {
                        memfree( tcb_p->stackMemory_p ); tcb_p->stackMemory_p = nullptr;
                    }

                    /*
                     * re-initialize task control block
                     */
                    tcb_p->dispose();

                    /*
                     * signal timer has been deleted
                     */
                    deleted = true;
                }

            }
            UnlockSystem(); if( !deleted ) { release( tcb_p ); }
        }

        /*
         * as Dispose( &aTimer ).
         */
        static void Dispose( Self& aTimer )
        {
            Dispose( &aTimer );
        }

    private:
        static void retain( mC::task *tcb_p )
        {
            mC::task *activeTask_p = activeTask();

            do
            {

                LockSystem()
                {

                    if( tcb_p->possessor_p == nullptr )
                    {
                        /*
                         * the active task is owning this primitive
                         */
                        tcb_p->possessor_p   = activeTask_p;
                        activeTask_p->result = mT::result::OK;
                    }
                    else
                    {
                        /*
                         * wait for the primitive to become available
                         */
                        prioritySuspend( tcb_p->waitingList, activeTask_p, mT::state::RETAIN_TIMER );
                    }

                }
                UnlockSystem();

                /*
                 * task scheduling happens here
                 *****************************************************************************
                 * the currently running task will only enter the following lines of code
                 * once the mutex was released by the owning task.
                 */

            }
            while( activeTask_p->result == mT::result::RETRY );

        }

        static void release( mC::task *tcb_p )
        {
            LockSystem()
            {
                /*
                 * nobody owns this primitive anymore
                 */
                tcb_p->possessor_p = nullptr;

                /*
                 * release the highest priority pending task to retry to retain the primitive
                 */
                if( resumeTask( tcb_p->waitingList, mT::result::RETRY ) )
                {
                    invokeScheduler();
                }

            }
            UnlockSystem();
        }

        mP_INLINE
        static void execute( mC::task *tcb_p )
        {
            retain( tcb_p );
            {
                tcb_p->timer();
            }
            release( tcb_p );
        }

    private:
        static void delayUntil( mC::task *tcb_p, uint32_t& waketime, uint32_t period )
        {
            /*
             * delay the active task for the specified tick period
             *******************************************************************
             * NOTE
             * timeout = mT::timeout::INFINITE will NOT be recognized by this function
             * the task will ALWAYS delay for the specified tick period
             *
             * NOTE
             * getTicks() and the insertion into the timer list must not be
             * separated by a tick. delayObject() sorts a waketime that is no
             * longer ahead of the tick counter into the overflow list, which
             * only becomes active when the counter wraps - the task would
             * then sleep for exactly 2^32 ticks.
             */
            uint32_t handle = tcb_p->enterCriticalSection();
            {
                uint32_t ticks = getTicks();

                /*
                 * return immediately if no timeout is specified
                 * or the timeout has already expired
                 */
                if( period  <= ticks - waketime )
                {
                    waketime = ticks;
                }
                else
                {
                    /*
                     * set the next waketime
                     */
                    waketime += period;

                    delayTaskUntil( tcb_p, waketime );
                    invokeScheduler();
                }

            }
            tcb_p->leaveCriticalSection( handle );

        }

        /*
         * NOTE
         * the entry takes the TCB, NOT the mP::timer handle: the OCB is
         * reference counted by handles only, so the handle whose address
         * was passed to Start() may die while other handles keep the timer
         * alive. the TCB cannot - it IS the running task.
         */
        [[noreturn]] static void timerEntry( mC::task *tcb_p, uint32_t delay )
        {
            uint32_t  waketime = getTicks();
            bool      autoReload;

            /*
             * if the timer starts expired, the timer callback is executed immediately
             */
            if( delay == START_EXPIRED )
            {
                /*
                 * immediately execute the timer callback
                 */
                execute( tcb_p );
            }
            else if( delay != 0 )
            {
                delayUntil( tcb_p, waketime, delay );
            }

            do
            {
                delayUntil( tcb_p, waketime, tcb_p->timerPeriod );

                /*
                 * execute the timer callback
                 */
                execute( tcb_p );

                /*
                 * share execution time
                 */
                yieldTask();

                /*
                 * get auto reload value
                 */
                autoReload = ( ( tcb_p->create & mT::create::TIMER_ONE_SHOT ) == 0 );
            }
            while( ( autoReload ) && ( !tcb_p->stopped ) );

            /*
             * stop the timer
             */
            LockSystem()
            {
                /*
                 * set stopped flag
                 */
                tcb_p->stopped = true;

                /*
                 * suspend the task
                 */
                suspendTask( tcb_p );
                invokeScheduler();
            }
            UnlockSystem();

            /*
             * shall never get here, but satisfy the [[noreturn]] attribute
             */
            while( true ) { }
        }

};

/**
 * class inline functions/variables
 *******************************************************************************
 */

/**
 * namespace end
 *******************************************************************************
 */
};  // namespace mP
};  // namespace microPlasma

#endif

