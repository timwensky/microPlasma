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
 * microPlasma LEVEL 6: mP::task
 *
 ******************************************************************************/
#ifndef __mP_task_HPP__
#define __mP_task_HPP__

/**
 * include files
 *******************************************************************************
 */
#include <cstring>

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
#if ( mP_ENABLE_TASK_LIST == 0 )
/*
 * task - a thread of execution with its own stack and priority
 *
 * priorities run from 0 (most urgent) to 31. the idle task occupies 32 and
 * cannot be requested. the worker is a std::function, so a lambda with
 * captures is fine.
 *
 * creation options (mT::create):
 *   TASK_SUSPENDED  created suspended, started with Resume()
 *   TASK_LAUNCH     keeps stack and parameters when deleted, so it can be
 *                   re-launched without being set up again
 *   TASK_RUN_ONCE   only together with TASK_LAUNCH: the worker is invalidated
 *                   after the first run
 *   SHORT_LIVED     control block and stack come from the dynamic heap
 *                   instead of the static region
 *
 * a task carries two independent notification channels that do not interact:
 * SIGNALS, a 32 bit set waited on with AwaitSignals(), and NOTIFICATIONS, a
 * counter waited on with AwaitNotification().
 *
 * NOTE
 * Resume() on a task that is waiting for something - not merely SUSPENDED -
 * hands it mT::result::ABORT, so the task can tell that it did not get what
 * it was waiting for.
 *
 * NOTE
 * where one form of a name takes a uint32_t and another one a pointer or a
 * bool in the same place, the other one is a template that takes only its
 * own type: a pointer to the object, uint32_t * or nullptr for result_p, a
 * pointer or nullptr for arg_p, a bool. so a number - 0 too, which would
 * also be a null pointer constant - goes to the uint32_t form:
 * t.Wait( 0 ) waits with timeout NONE, task( worker, 0 ) runs at
 * priority 0, AwaitSignals( bits, 100 ) waits 100 ticks
 */
class task final: public object<mC::task>
#else
class task final: public dll::node<task>, public object<mC::task>
#endif
{
    private:
        using Self = task;
        using Core = mC::task;

    public:
        using worker_t = Core::worker_t;

    public:
        /*
         * creates a task without a worker: nothing runs until it is set up with
         * operator () or, with create::TASK_LAUNCH, started with Launch().
         */
        task( mT::create create = mT::create::NONE ): object<Core>( create )
        {
        #if ( mP_ENABLE_TASK_LIST != 0 )
            LockScheduler()
            {
                _tasklist.AddTail( this ); ++_taskCount;
            }
            UnlockScheduler();
        #endif
        }

        /*
         * creates a task that runs worker( task_p, arg_p ) with the default priority
         * (mP_DEFAULT_TASK_PRIORITY) and stack (mP_DEFAULT_STACK_SIZE, in 32-bit
         * words). it starts at once - before mP::kernel::Run() it becomes ready and
         * runs once the scheduler starts - unless create holds TASK_SUSPENDED (started
         * with Resume()) or TASK_LAUNCH (started with Launch()). the task ends when the
         * worker returns.
         *
         * priorities run from 0, the most urgent, to 31. a priority of 32 or more, or
         * a stack below mP_MINIMUM_STACK_SIZE, creates nothing: the task stays without
         * a worker.
         */
        task( worker_t worker, mT::create create = mT::create::NONE ): task( create )
        {
            operator () ( std::move( worker ) );
        }

        /*
         * as task( worker, create ), with the priority given.
         */
        task( worker_t worker, uint32_t priority, mT::create create = mT::create::NONE ): task( create )
        {
            operator () ( std::move( worker ), priority );
        }

        /*
         * as task( worker, create ), with priority and stack size (32-bit words) given.
         */
        task( worker_t worker, uint32_t priority, size_t stackSize, mT::create create = mT::create::NONE ): task( create )
        {
            operator () ( std::move( worker ), priority, stackSize );
        }

        /*
         * as task( worker, create ); arg_p is handed to the worker.
         */
        template<typename V, typename std::enable_if<( std::is_pointer<V>::value || std::is_null_pointer<V>::value ) &&
                                                       std::is_convertible<V, void *>::value, void>::type* = nullptr>
        task( worker_t worker, V arg_p, mT::create create = mT::create::NONE ): task( create )
        {
            operator () ( std::move( worker ), arg_p );
        }

        /*
         * as task( worker, create ), with the argument for the worker and the priority.
         */
        template<typename V, typename std::enable_if<( std::is_pointer<V>::value || std::is_null_pointer<V>::value ) &&
                                                       std::is_convertible<V, void *>::value, void>::type* = nullptr>
        task( worker_t worker, V arg_p, uint32_t priority, mT::create create = mT::create::NONE ): task( create )
        {
            operator () ( std::move( worker ), arg_p, priority );
        }

        /*
         * as task( worker, create ), with everything given.
         */
        task( worker_t worker, void *arg_p, uint32_t priority, size_t stackSize, mT::create create = mT::create::NONE ): task( create )
        {
            operator () ( std::move( worker ), arg_p, priority, stackSize );
        }

        task( const task& other ): object<Core>( other )
        {
        #if ( mP_ENABLE_TASK_LIST != 0 )
            LockScheduler()
            {
                _tasklist.AddTail( this ); ++_taskCount;
            }
            UnlockScheduler();
        #endif
        }

        task( task&& other ): task( other )
        {
        }

        ~task()
        {
        #if ( mP_ENABLE_TASK_LIST != 0 )
            LockScheduler()
            {
                dll::node<task>::Remove(); --_taskCount;
            }
            UnlockScheduler();
        #endif

            object<Core>::release();
        }

        /*
         * copy-and-swap idiom for handle assignment
         */
        mP_COPY_SWAP( Self, Core )

        /*
         * sets the task up anew with this worker, as operator () ( worker ).
         */
        const task& operator = ( worker_t worker )
        {
            operator () ( std::move( worker ) );
            return( *this );
        }

    public:
        /*
         * for a task created with TASK_LAUNCH: prepares it with the default priority
         * and stack, without starting it - Launch() starts it. false for any other
         * task.
         */
        bool operator () ()
        {
            return( operator () ( mP_DEFAULT_TASK_PRIORITY ) );
        }

        /*
         * as operator () (), with the priority given.
         */
        bool operator () ( uint32_t priority )
        {
            return( operator () ( priority, mP_DEFAULT_STACK_SIZE ) );
        }

        /*
         * as operator () (), with priority and stack size (32-bit words) given.
         */
        bool operator () ( uint32_t priority, size_t stackSize )
        {

            if( ( (this->_ocb_p)->create & mT::create::TASK_LAUNCH ) == 0 )
            {
                return( false );
            }

            return( operator () ( nullptr, nullptr, priority, stackSize ) );
        }

        /*
         * sets the task up anew: ends what it ran before and starts the worker with
         * the default priority and stack, as the constructor does - TASK_SUSPENDED and
         * TASK_LAUNCH of the creation apply again. returns false and does nothing for
         * a priority of 32 or more or a stack below mP_MINIMUM_STACK_SIZE.
         */
        bool operator () ( worker_t worker )
        {
            return( operator () ( std::move( worker ), nullptr, mP_DEFAULT_TASK_PRIORITY, mP_DEFAULT_STACK_SIZE ) );
        }

        /*
         * as operator () ( worker ), with the priority given.
         */
        bool operator () ( worker_t worker, uint32_t priority )
        {
            return( operator () ( std::move( worker ), nullptr, priority, mP_DEFAULT_STACK_SIZE ) );
        }

        /*
         * as operator () ( worker ), with priority and stack size given.
         */
        bool operator () ( worker_t worker, uint32_t priority, size_t stackSize )
        {
            return( operator () ( std::move( worker ), nullptr, priority, stackSize ) );
        }

        /*
         * as operator () ( worker ); arg_p is handed to the worker.
         */
        template<typename V, typename std::enable_if<( std::is_pointer<V>::value || std::is_null_pointer<V>::value ) &&
                                                       std::is_convertible<V, void *>::value, void>::type* = nullptr>
        bool operator () ( worker_t worker, V arg_p )
        {
            return( operator () ( std::move( worker ), arg_p, mP_DEFAULT_TASK_PRIORITY, mP_DEFAULT_STACK_SIZE ) );
        }

        /*
         * as operator () ( worker ), with the argument and the priority given.
         */
        template<typename V, typename std::enable_if<( std::is_pointer<V>::value || std::is_null_pointer<V>::value ) &&
                                                       std::is_convertible<V, void *>::value, void>::type* = nullptr>
        bool operator () ( worker_t worker, V arg_p, uint32_t priority )
        {
            return( operator () ( std::move( worker ), arg_p, priority, mP_DEFAULT_STACK_SIZE ) );
        }

        /*
         * as operator () ( worker ), with everything given.
         */
        bool operator () ( worker_t worker, void *arg_p, uint32_t priority, size_t stackSize )
        {

            if( ( priority  >= PRIORITIES            ) ||
                ( stackSize <  mP_MINIMUM_STACK_SIZE ) )
            {
                return( false );
            }

            /*
             * call internal task creation
             */
            createTask( std::move( worker ), arg_p, priority, stackSize );

            return( true );
        }

        /*
         * starts a task created with TASK_LAUNCH once more, with the worker and
         * argument it had. true when it was started; false when it is not a launch
         * task or has not ended yet. with TASK_RUN_ONCE the worker is gone after the
         * first run, so a second Launch() needs a worker.
         */
        bool Launch()
        {
            return( createTask( nullptr, nullptr ) );
        }

        /*
         * as Launch(), with a new argument for the worker.
         */
        bool Launch( void *arg_p )
        {
            return( createTask( nullptr, arg_p ) );
        }

        /*
         * as Launch(), with a new worker.
         */
        bool Launch( worker_t worker )
        {
            return( createTask( std::move( worker ), nullptr ) );
        }

        /*
         * as Launch(), with a new worker and argument.
         */
        bool Launch( worker_t worker, void *arg_p )
        {
            return( createTask( std::move( worker ), arg_p ) );
        }

        /*
         * sets the name of the task, cut to mP_SUPPORT_TASK_NAME characters; returns
         * nullptr. does nothing with mP_SUPPORT_TASK_NAME 0.
         */
        const char *Name( const char name[] )
        {
        #if ( mP_SUPPORT_TASK_NAME != 0 )
            return( Name( this, name ) );
        #else
            (void) name;
            return( nullptr );
        #endif
        }

        /*
         * the name of the task, or nullptr when it has none or names are switched off
         * (mP_SUPPORT_TASK_NAME 0).
         */
        const char *Name()
        {
        #if ( mP_SUPPORT_TASK_NAME != 0 )
            return( Name( this, nullptr ) );
        #else
            return( nullptr );
        #endif
        }

        /*
         * the priority of the task, 0 (most urgent) to 31, as set - not a priority it
         * runs at for the moment on behalf of a waiting task.
         */
        uint32_t GetPriority()
        {
            return( GetPriority( this ) );
        }

        /*
         * gives the task a new priority, 0 to 31; a ready task is scheduled anew at
         * once. false and no change for 32 or more.
         */
        bool SetPriority( uint32_t newPriority )
        {
            return( SetPriority( this, newPriority ) );
        }

        /*
         * the state of the task right now: ready or active, suspended, waiting (and on
         * what), or DELETED when it has not started or has ended.
         */
        mT::state GetState()
        {
            return( GetState( this ) );
        }

        /*
         * suspends the task until Resume(). a task that has ended or is already
         * suspended stays as it is. a task that suspends itself uses SuspendSelf().
         */
        void Suspend()
        {
            Suspend( this );
        }

        /*
         * resumes the task. a suspended task continues; a task that waits for
         * something stops waiting, and its wait returns ABORT. a task that has ended
         * stays ended.
         */
        void Resume()
        {
            Resume( this );
        }

        /*
         * as Resume().
         */
        void ResumeFromISR()
        {
            ResumeFromISR( this );
        }

        /*
         * ends the task, wherever it is: it does not run again, and every task waiting
         * for its end with Wait() resumes with OK. the stack goes back to the heap,
         * except for a task created with TASK_LAUNCH, which keeps it for Launch().
         *
         * WARNING
         * never on a running task, and neither Delete() nor the destructor of its
         * last handle: it stops wherever it is and leaves no function. no destructor
         * of a local object runs, a lock or mutex it holds is broken open with the
         * data under it half changed, and a mutexslim it holds is never given back.
         * tell the task to end instead and join it with Wait(), see the user manual
         */
        void Dispose()
        {
            Dispose( this );
        }

        /*
         * sets the bits signals and clears the bits nosignals among the 32 signals of
         * the task, in one step. a task waiting in AwaitSignals() looks at them again.
         */
        void Signal( uint32_t signals, uint32_t nosignals = 0 )
        {
            Signal( this, signals, nosignals );
        }

        /*
         * as Signal().
         */
        void SignalFromISR( uint32_t signals, uint32_t nosignals = 0 )
        {
            SignalFromISR( this, signals, nosignals );
        }

        /*
         * clears signals of the task without waking it, by default all of them. to wake
         * a task that waits for signals to be cleared, use Signal( 0, signals ).
         */
        void Unsignal( uint32_t signals = (uint32_t) ~0 )
        {
            ClearSignals( this, signals );
        }

        /*
         * as Unsignal().
         */
        void UnsignalFromISR( uint32_t signals = (uint32_t) ~0 )
        {
            ClearSignalsFromISR( this, signals );
        }

        /*
         * counts up the notifications of the task by one; a task waiting in
         * AwaitNotification() continues.
         */
        void Notify()
        {
            Notify( this );
        }

        /*
         * as Notify().
         */
        void NotifyFromISR()
        {
            NotifyFromISR( this );
        }

        /*
         * the calling task waits up to timeout ticks until this task has ended.
         *
         * OK       the task has ended, or had not started or had ended already
         * TIMEOUT  it was still running when the timeout ran out, or timeout was NONE
         * ABORT    the wait was aborted: the caller was resumed or aborted
         */
        mT::result Wait( uint32_t timeout = mT::timeout::INFINITE )
        {
            return( Wait( this, timeout ) );
        }

        /*
         * the least free stack the task has had so far, in 32-bit words. with
         * mP_ENABLE_STACK_ANALYSIS 0 always 0.
         */
        size_t GetFreeStack()
        {
            return( GetFreeStack( this ) );
        }

        /*
         * aborts the task, as Abort( task_p ).
         */
        void Abort()
        {
            Abort( this );
        }

        /*
         * switches the monitoring of the task on or off, see Monitor( task_p, on ).
         */
        void Monitor( bool on = true )
        {
            Monitor( this, on );
        }

        /*
         * whether the task is monitored and has not reported in the running round,
         * see Missing( task_p ).
         */
        bool Missing()
        {
            return( Missing( this ) );
        }

    private:
        /*
         * special constructor for the idle task, called by mP::kernel::Run(). it
         * takes the control block by reference, so that neither a number nor nullptr
         * reaches it: task( worker, 0 ) and task( worker, nullptr ) go to the public
         * constructors
         */
        task( worker_t worker, mC::task& tcb ): object( &tcb )
        {
            createTask( std::move( worker ), nullptr, PRIORITIES, mP_MINIMUM_STACK_SIZE );
        }

        /*
         * internal private task creation function which omits parameter checking
         */
        void createTask( worker_t worker, void *arg_p, uint32_t priority, size_t stackSize )
        {
            mC::task *tcb_p = this->_ocb_p;

            LockScheduler()
            {
                /*
                 * delete the task in case it is still active
                 */
                Dispose();

                /*
                 * allocate stack memory
                 */
                tcb_p->createStack( stackSize );

                /*
                 * initialize the stack if applicabale
                 * launcher tasks initialize their stack when launched, therefore it is not necessary to do it here
                 * (unless stack analysis is enabled)
                 */
            #if ( mP_ENABLE_STACK_ANALYSIS == 0 )
                if( ( tcb_p->create & mT::create::TASK_LAUNCH ) == 0 )
            #endif
                {
                    tcb_p->initStack( (uint32_t) this, (uint32_t) &taskEntry, (uint32_t) arg_p );
                }

                /*
                 * setup initial values
                 */
                tcb_p->state           = ( ( tcb_p->create & mT::create::TASK_LAUNCH ) == 0 ) ? mT::state::SUSPENDED : mT::state::DELETED;
                tcb_p->result          = mT::result::OK;    // for sanity only
                tcb_p->resumePriority  =                    // for sanity only
                tcb_p->actualPriority  =
                tcb_p->masterPriority  = priority;
                tcb_p->signals         =                    // for sanity only
                tcb_p->notificationCnt = 0;                 // for sanity only
                tcb_p->aborted         = false;             // for sanity only
             #if ( mP_SUPPORT_TASK_ABORT != 0 )
                tcb_p->confirm         = false;             // for sanity only
             #endif

                /*
                 * save the worker
                 */
                tcb_p->worker = std::move( worker );

                /*
                 * resume the task if demanded
                 */
                if( ( tcb_p->create & ( mT::create::TASK_SUSPENDED | mT::create::TASK_LAUNCH ) ) == 0 )
                {
                    Resume();
                }

            }
            UnlockScheduler();

        }

        /*
         * internal private task creation function for task with attribute TASK_LAUNCH called by member function Launch(...)
         */
        bool createTask( worker_t worker, void *arg_p )
        {
            mC::task *tcb_p = this->_ocb_p;
            bool      created;

            LockScheduler()
            {

                if( created = ( ( ( tcb_p->create & mT::create::TASK_LAUNCH ) != 0 ) &&
                                (   tcb_p->state == mT::state::DELETED ) ); created )
                {
                    /*
                     * re-initialize the stack
                     * NOTE
                     * at this point the stack memory is already allocated
                     * therefore it only needs to be re-initialized
                     */
                    tcb_p->initStack( (uint32_t) this, (uint32_t) &taskEntry, (uint32_t) arg_p );

                    /*
                     * setup initial state
                     * NOTE
                     * all other values were previously set by Dispose
                     */
                    tcb_p->state = mT::state::SUSPENDED;

                    /*
                     * save the worker if applicable
                     */
                    if( worker )
                    {
                        tcb_p->worker = std::move( worker );
                    }

                    /*
                     * resume the task
                     * NOTE
                     * at this point the task is always meant to be resumed
                     */
                    Resume();
                }

            }
            UnlockScheduler();

            return( created );
        }

        /*
         * only the kernel is allowed to call the private functions
         * this way the user is forced to create tasks with higher
         * priorities than the idle task
         */
        friend class mP::kernel;

    public:
        /*
         * the calling task sleeps for timeout ticks, measured from now.
         *
         * OK       slept the full time
         * TIMEOUT  timeout was NONE: returns at once without sleeping
         * ABORT    woken early: resumed or aborted
         *
         * INFINITE sleeps until Resume().
         */
        static mT::result Delay( uint32_t timeout )
        {
            /*
             * return immediately if no timeout is specified
             */
            if( timeout == mT::timeout::NONE )
            {
                return( mT::result::TIMEOUT );
            }

            /*
             * delay the active task for the specified tick period
             *******************************************************************
             * NOTE
             * timeout = mT::timeout::INFINITE will be recognized by this function
             * the task will be suspended in this case
             */
            mC::task *activeTask_p = activeTask();

            uint32_t handle = activeTask_p->enterCriticalSection();
            {
                trivialDelay( activeTask_p, timeout );
            }
            activeTask_p->leaveCriticalSection( handle );

            return( activeTask_p->result );
        }

        /*
         * sleeps until waketime + timeout and moves waketime on by timeout: a period
         * without drift, whatever the loop costs. set waketime to mP::kernel::Ticks()
         * once before the loop.
         *
         * OK       slept until the next point of the period
         * TIMEOUT  that point had passed already, or timeout was NONE: returns at
         *          once, and waketime is set to now - the period starts anew
         * ABORT    woken early: resumed or aborted
         *
         * INFINITE is not treated apart here: it is a period of 2^32 - 1 ticks.
         */
        static mT::result DelayUntil( uint32_t& waketime, uint32_t timeout )
        {
            mC::task *activeTask_p = activeTask();
            bool      expired;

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
            uint32_t handle = activeTask_p->enterCriticalSection();
            {
                uint32_t ticks = getTicks();

                /*
                 * return immediately if no timeout is specified
                 * or the timeout has already expired
                 */
                if( expired = ( ( timeout == mT::timeout::NONE ) ||
                                ( timeout <= ticks - waketime  ) ); expired )
                {
                    waketime = ticks;
                }
                else
                {
                    /*
                     * set the next waketime
                     */
                    waketime += timeout;

                    trivialDelayUntil( activeTask_p, waketime );
                }

            }
            activeTask_p->leaveCriticalSection( handle );

            return( ( expired ) ? mT::result::TIMEOUT : activeTask_p->result );
        }

        /*
         * the signals of the calling task.
         */
        static uint32_t GetSignals()
        {
            return( activeTask()->signals );
        }

        /*
         * the signals of the calling task within mask.
         */
        static uint32_t GetSignals( uint32_t mask )
        {
            return( activeTask()->signals & mask );
        }

        /*
         * the signals of the calling task; with reset they are cleared in the same
         * step.
         */
        /*
         * NOTE
         * LockCore() on purpose, not enterCriticalSection(): the access is a
         * two instruction read-modify-write on the ACTIVE task's own signals.
         * the core lock is a single BASEPRI write and blocks every interrupt
         * that is allowed to use the API at all (mP_NVIC_HIGHEST_PRIORITY),
         * while enterCriticalSection() would additionally run the conditional
         * NVIC backup/mask block - more runtime than the access itself.
         */
        template<typename B, typename std::enable_if<std::is_same<B, bool>::value, void>::type* = nullptr>
        static uint32_t GetSignals( B reset )
        {
            mC::task *activeTask_p = activeTask();
            uint32_t  signals;

            LockCore()
            {
                signals = activeTask_p->signals;

                if( reset )
                {
                    activeTask_p->signals = 0;
                }

            }
            UnlockCore();

            return( signals );
        }

        /*
         * the signals of the calling task within mask; with reset those within mask
         * are cleared in the same step.
         */
        static uint32_t GetSignals( uint32_t mask, bool reset )
        {
            mC::task *activeTask_p = activeTask();
            uint32_t  signals;

            LockCore()
            {
                signals = ( activeTask_p->signals & mask );

                if( reset )
                {
                    activeTask_p->signals &= ~mask;
                }

            }
            UnlockCore();

            return( signals );
        }

        /*
         * waits until any signal of the calling task is set and returns them all;
         * 0 when the wait ended otherwise (aborted).
         */
        static uint32_t AwaitAnySignals()
        {
            uint32_t signals = ~0;

            if( AwaitSignals( signals, mT::await::ANY, false, &signals, mT::timeout::INFINITE ) == mT::result::OK )
            {
                return( signals );
            }

            return( 0 );
        }

        /*
         * as AwaitAnySignals(), for at most tmo ticks; 0 when nothing came.
         */
        static uint32_t AwaitAnySignals( uint32_t tmo )
        {
            uint32_t signals = ~0;

            if( AwaitSignals( signals, mT::await::ANY, false, &signals, tmo ) == mT::result::OK )
            {
                return( signals );
            }

            return( 0 );
        }

        /*
         * as AwaitAnySignals(); with clearOnExit the signals returned are cleared.
         */
        template<typename B, typename std::enable_if<std::is_same<B, bool>::value, void>::type* = nullptr>
        static uint32_t AwaitAnySignals( B clearOnExit )
        {
            uint32_t signals = ~0;

            if( AwaitSignals( signals, mT::await::ANY, clearOnExit, &signals, mT::timeout::INFINITE ) == mT::result::OK )
            {
                return( signals );
            }

            return( 0 );
        }

        /*
         * as AwaitAnySignals( clearOnExit ), for at most tmo ticks.
         */
        static uint32_t AwaitAnySignals( bool clearOnExit, uint32_t tmo )
        {
            uint32_t signals = ~0;

            if( AwaitSignals( signals, mT::await::ANY, clearOnExit, &signals, tmo ) == mT::result::OK )
            {
                return( signals );
            }

            return( 0 );
        }

        /*
         * waits until all of the signals given are set, see the full form below.
         */
        static mT::result AwaitSignals( uint32_t signals )
        {
            return( AwaitSignals( signals, mT::await::ALL, false, nullptr, mT::timeout::INFINITE ) );
        }

        /*
         * see the full form below.
         */
        static mT::result AwaitSignals( uint32_t signals, uint32_t timeout )
        {
            return( AwaitSignals( signals, mT::await::ALL, false, nullptr, timeout ) );
        }

        /*
         * see the full form below.
         */
        template<typename B, typename std::enable_if<std::is_same<B, bool>::value, void>::type* = nullptr>
        static mT::result AwaitSignals( uint32_t signals, B clearOnExit )
        {
            return( AwaitSignals( signals, mT::await::ALL, clearOnExit, nullptr, mT::timeout::INFINITE ) );
        }

        /*
         * see the full form below.
         */
        static mT::result AwaitSignals( uint32_t signals, bool clearOnExit, uint32_t timeout )
        {
            return( AwaitSignals( signals, mT::await::ALL, clearOnExit, nullptr, timeout ) );
        }

        /*
         * see the full form below.
         */
        template<typename R, typename std::enable_if<( std::is_pointer<R>::value || std::is_null_pointer<R>::value ) &&
                                                       std::is_convertible<R, uint32_t *>::value, void>::type* = nullptr>
        static mT::result AwaitSignals( uint32_t signals, R result_p )
        {
            return( AwaitSignals( signals, mT::await::ALL, false, result_p, mT::timeout::INFINITE ) );
        }

        /*
         * see the full form below.
         */
        template<typename R, typename std::enable_if<( std::is_pointer<R>::value || std::is_null_pointer<R>::value ) &&
                                                       std::is_convertible<R, uint32_t *>::value, void>::type* = nullptr>
        static mT::result AwaitSignals( uint32_t signals, R result_p, uint32_t timeout )
        {
            return( AwaitSignals( signals, mT::await::ALL, false, result_p, timeout ) );
        }

        /*
         * see the full form below.
         */
        template<typename R, typename std::enable_if<( std::is_pointer<R>::value || std::is_null_pointer<R>::value ) &&
                                                       std::is_convertible<R, uint32_t *>::value, void>::type* = nullptr>
        static mT::result AwaitSignals( uint32_t signals, bool clearOnExit, R result_p )
        {
            return( AwaitSignals( signals, mT::await::ALL, clearOnExit, result_p, mT::timeout::INFINITE ) );
        }

        /*
         * see the full form below.
         */
        static mT::result AwaitSignals( uint32_t signals, bool clearOnExit, uint32_t *result_p, uint32_t timeout )
        {
            return( AwaitSignals( signals, mT::await::ALL, clearOnExit, result_p, timeout ) );
        }

        /*
         * see the full form below.
         */
        static mT::result AwaitSignals( uint32_t signals, mT::await await )
        {
            return( AwaitSignals( signals, await, false, nullptr, mT::timeout::INFINITE ) );
        }

        /*
         * see the full form below.
         */
        static mT::result AwaitSignals( uint32_t signals, mT::await await, uint32_t timeout )
        {
            return( AwaitSignals( signals, await, false, nullptr, timeout ) );
        }

        /*
         * see the full form below.
         */
        template<typename B, typename std::enable_if<std::is_same<B, bool>::value, void>::type* = nullptr>
        static mT::result AwaitSignals( uint32_t signals, mT::await await, B clearOnExit )
        {
            return( AwaitSignals( signals, await, clearOnExit, nullptr, mT::timeout::INFINITE ) );
        }

        /*
         * see the full form below.
         */
        static mT::result AwaitSignals( uint32_t signals, mT::await await, bool clearOnExit, uint32_t timeout )
        {
            return( AwaitSignals( signals, await, clearOnExit, nullptr, timeout ) );
        }

        /*
         * see the full form below.
         */
        template<typename R, typename std::enable_if<( std::is_pointer<R>::value || std::is_null_pointer<R>::value ) &&
                                                       std::is_convertible<R, uint32_t *>::value, void>::type* = nullptr>
        static mT::result AwaitSignals( uint32_t signals, mT::await await, R result_p )
        {
            return( AwaitSignals( signals, await, false, result_p, mT::timeout::INFINITE ) );
        }

        /*
         * see the full form below.
         */
        template<typename R, typename std::enable_if<( std::is_pointer<R>::value || std::is_null_pointer<R>::value ) &&
                                                       std::is_convertible<R, uint32_t *>::value, void>::type* = nullptr>
        static mT::result AwaitSignals( uint32_t signals, mT::await await, R result_p, uint32_t timeout )
        {
            return( AwaitSignals( signals, await, false, result_p, timeout ) );
        }

        /*
         * see the full form below.
         */
        template<typename R, typename std::enable_if<( std::is_pointer<R>::value || std::is_null_pointer<R>::value ) &&
                                                       std::is_convertible<R, uint32_t *>::value, void>::type* = nullptr>
        static mT::result AwaitSignals( uint32_t signals, mT::await await, bool clearOnExit, R result_p )
        {
            return( AwaitSignals( signals, await, clearOnExit, result_p, mT::timeout::INFINITE ) );
        }

        /*
         * the calling task waits up to timeout ticks for its own signals: ANY waits
         * until one of the signals given is set, ALL (the default of the shorter
         * forms) until all of them are; ANY_RESET and ALL_RESET wait for them to be
         * cleared instead. result_p, if given, receives the signals given that are set
         * at the end. with clearOnExit the signals that were set are cleared.
         *
         * OK       the condition holds - checked at once, before any waiting
         * TIMEOUT  it did not hold within timeout
         * ABORT    the wait was aborted: the task was resumed or aborted
         */
        /*
         * NOTE on the ..._RESET await variants
         *
         * mT::await::ANY_RESET / ALL_RESET / RESET wait for the given signals
         * to be CLEARED instead of set - the same convention mP::flags::Wait()
         * uses.
         * the waker for that is Signal( 0, mask ): it clears mask
         * and resumes a task sitting in AWAIT_SIGNALS.
         * Unsignal() / ClearSignals() deliberately do NOT resume anybody, see
         * the note there.
         */
        static mT::result AwaitSignals( uint32_t signals, mT::await await, bool clearOnExit, uint32_t *result_p, uint32_t timeout )
        {
            mC::task *activeTask_p = activeTask();
            uint32_t  begin        = getTicks();
            uint32_t  bits         = signals;

            if( await >= mT::await::ANY_RESET )
            {
                /*
                 * handle RESET await: wait for the signals to be CLEARED
                 * instead of set, then fold back to ANY / ALL
                 * same convention as mP::flags::Wait()
                 */
                bits   = 0;
                await -= mT::await::ANY_RESET;
            }

            /*
             * loop as long as signals are received, the timeout is not expired & the signals awaited are not set
             */
            do
            {

                uint32_t handle = activeTask_p->enterCriticalSection();
                {
                    /*
                     * calculate result
                     */
                    uint32_t result  = ( signals & activeTask_p->signals );
                    uint32_t matched = result ^ bits;
                    bool     awaited;

                    /*
                     * check signaling state
                     */
                    if( await == mT::await::ANY )
                    {
                        awaited = ( matched != signals );
                    }
                    else
                    {
                        awaited = ( matched == 0 );
                    }

                    if( awaited )
                    {
                        /*
                         * set return value
                         */
                        if( result_p != nullptr )
                        {
                            *result_p = result;
                        }

                        /*
                         * clear signals on exit
                         */
                        if( clearOnExit )
                        {
                            activeTask_p->signals &= (uint32_t) ~result;
                        }

                        /*
                         * waiting succesful
                         */
                        activeTask_p->result = mT::result::OK;
                    }
                    else
                    {
                        uint32_t total = ( timeout != mT::timeout::INFINITE ) ? getTicks() - begin : 0;

                        if( timeout > total )
                        {
                            /*
                             * wait for signals
                             */
                            trivialDelay( activeTask_p, timeout - total, mT::state::AWAIT_SIGNALS );
                        }
                        else
                        {
                            /*
                             * waiting not successful
                             */
                            activeTask_p->result = mT::result::TIMEOUT;
                        }

                    }

                }
                activeTask_p->leaveCriticalSection( handle );

            }
            while( activeTask_p->result == mT::result::RETRY );

            return( activeTask_p->result );
        }

        /*
         * sets the bits signals and clears the bits nosignals of the task task_p in one
         * step. if that changes them and the task waits in AwaitSignals(), it looks at
         * them again.
         */
        template<typename P, typename std::enable_if<std::is_convertible<P *, task *>::value, void>::type* = nullptr>
        static void Signal( P *task_p, uint32_t signals, uint32_t nosignals = 0 )
        {
            mC::task *tcb_p = task_p->_ocb_p;

            uint32_t handle = tcb_p->enterCriticalSection();
            {
                uint32_t s  = tcb_p->signals;
                         s &= ~nosignals;
                         s |= signals;

                if( tcb_p->signals != s )
                {
                    tcb_p->signals  = s;

                    /*
                     * resume the task if it is waiting for signals
                     */
                    if( tcb_p->state == mT::state::AWAIT_SIGNALS )
                    {

                        if( resumeTask( tcb_p, mT::result::RETRY ) )
                        {
                            invokeScheduler();
                        }

                    }

                }

            }
            tcb_p->leaveCriticalSection( handle );

        }

        /*
         * as Signal( task_p, signals, nosignals ).
         */
        static void Signal( task& aTask, uint32_t signals, uint32_t nosignals = 0 )
        {
            Signal( &aTask, signals, nosignals );
        }

        /*
         * as Signal( task_p, signals, nosignals ).
         */
        template<typename P, typename std::enable_if<std::is_convertible<P *, task *>::value, void>::type* = nullptr>
        static void SignalFromISR( P *task_p, uint32_t signals, uint32_t nosignals = 0 )
        {
            Signal( task_p, signals, nosignals );
        }

        /*
         * as Signal( task_p, signals, nosignals ).
         */
        static void SignalFromISR( task& aTask, uint32_t signals, uint32_t nosignals = 0 )
        {
            SignalFromISR( &aTask, signals, nosignals );
        }

        /*
         * sets and clears signals of the calling task itself, as Signal() does.
         */
        static void SignalSelf( uint32_t signals, uint32_t nosignals = 0 )
        {
            mC::task *tcb_p = activeTask();

            /*
             * modify signals
             * use a core lock quickly since the runtime is very short
             */
            LockCore()
            {
                tcb_p->signals &= ~nosignals;
                tcb_p->signals |= signals;
            }
            UnlockCore();

        }

        /*
         * clears signals of task_p, by default all of them, without waking it.
         */
        /*
         * NOTE
         * clears WITHOUT resuming, on purpose: this is the quiet variant and
         * is callable from an ISR without ever causing a context switch.
         * it must stay that way - existing projects rely on it.
         * use Signal( task_p, 0, signals ) instead if a task waiting with
         * mT::await::..._RESET shall be resumed.
         */
        template<typename P, typename std::enable_if<std::is_convertible<P *, task *>::value, void>::type* = nullptr>
        static void ClearSignals( P *task_p, uint32_t signals = (uint32_t) ~0 )
        {
            /*
             * clear signals
             * use a core lock quickly since the runtime is very short
             */
            LockCore()
            {
                (task_p->_ocb_p)->signals &= (uint32_t) ~signals;
            }
            UnlockCore();

        }

        /*
         * as ClearSignals( task_p, signals ).
         */
        static void ClearSignals( task& aTask, uint32_t signals = (uint32_t) ~0 )
        {
            ClearSignals( &aTask, signals );
        }

        /*
         * as ClearSignals( task_p, signals ).
         */
        static void ClearSignalsFromISR( task *task_p, uint32_t signals = (uint32_t) ~0 )
        {
            ClearSignals( task_p, signals );
        }

        /*
         * as ClearSignals( task_p, signals ).
         */
        static void ClearSignalsFromISR( task& aTask, uint32_t signals = (uint32_t) ~0 )
        {
            ClearSignalsFromISR( &aTask, signals );
        }

        /*
         * clears signals of the calling task, by default all of them.
         */
        static void ClearSignals( uint32_t signals = (uint32_t) ~0 )
        {
            /*
             * clear signals
             * use a core lock quickly since the runtime is very short
             */
            LockCore()
            {
                activeTask()->signals &= (uint32_t) ~signals;
            }
            UnlockCore();

        }

        /*
         * waits until the calling task has at least one notification, see the full
         * form below.
         */
        static mT::result AwaitNotification()
        {
            return( AwaitNotification( mT::action::NONE, mT::timeout::INFINITE ) );
        }

        /*
         * see the full form below.
         */
        static mT::result AwaitNotification( mT::action actionOnEntry )
        {
            return( AwaitNotification( actionOnEntry, mT::timeout::INFINITE ) );
        }

        /*
         * see the full form below.
         */
        static mT::result AwaitNotification( uint32_t timeout )
        {
            return( AwaitNotification( mT::action::NONE, timeout ) );
        }

        /*
         * the calling task waits up to timeout ticks until it has at least one
         * notification. actionOnEntry first works on the notifications already there:
         * CLEAR drops them all, DECREMENT drops one, NONE keeps them. waiting itself
         * takes none away; use ClearNotification() for that.
         *
         * OK       a notification is there
         * TIMEOUT  none came within timeout, or timeout was NONE and there was none
         * ABORT    the wait was aborted: the task was resumed or aborted
         */
        static mT::result AwaitNotification( mT::action actionOnEntry, uint32_t timeout )
        {
            mC::task *activeTask_p = activeTask();

            uint32_t handle = activeTask_p->enterCriticalSection();
            {
                /*
                 * clear previous notifications if demanded
                 */
                if( ( actionOnEntry                 != mT::action::NONE ) &&
                    ( activeTask_p->notificationCnt != 0                ) )
                {

                    if( actionOnEntry == mT::action::CLEAR )
                    {
                        activeTask_p->notificationCnt = 0;
                    }
                    else if( actionOnEntry == mT::action::DECREMENT )
                    {
                        --activeTask_p->notificationCnt;
                    }

                }

                if( activeTask_p->notificationCnt != 0 )
                {
                    /*
                     * notification received
                     */
                    activeTask_p->result = mT::result::OK;
                }
                else if( timeout == mT::timeout::NONE )
                {
                    /*
                     * no notification received
                     */
                    activeTask_p->result = mT::result::TIMEOUT;
                }
                else
                {
                    /*
                     * wait for notification
                     */
                    trivialDelay( activeTask_p, timeout, mT::state::AWAIT_NOTIFICATION );
                }

            }
            activeTask_p->leaveCriticalSection( handle );

            return( activeTask_p->result );
        }

        /*
         * works on the notifications of the calling task: CLEAR, the default, drops
         * them all, DECREMENT drops one, NONE does nothing.
         */
        static void ClearNotification( mT::action action = mT::action::CLEAR )
        {
            mC::task *activeTask_p = activeTask();

            uint32_t handle = activeTask_p->enterCriticalSection();
            {
                /*
                 * clear notifications if demanded
                 */
                if( ( action                        != mT::action::NONE ) &&
                    ( activeTask_p->notificationCnt != 0                ) )
                {

                    if( action == mT::action::CLEAR )
                    {
                        activeTask_p->notificationCnt = 0;
                    }
                    else if( action == mT::action::DECREMENT )
                    {
                        --activeTask_p->notificationCnt;
                    }

                }

            }
            activeTask_p->leaveCriticalSection( handle );
        }

        /*
         * counts up the notifications of task_p by one; if it waits in
         * AwaitNotification(), it continues.
         */
        static void Notify( task *task_p )
        {
            mC::task *tcb_p = task_p->_ocb_p;

            uint32_t handle = tcb_p->enterCriticalSection();
            {
                ++tcb_p->notificationCnt;

                /*
                 * resume the task if it is waiting for a notification
                 */
                if( tcb_p->state == mT::state::AWAIT_NOTIFICATION )
                {

                    if( resumeTask( tcb_p ) )
                    {
                        invokeScheduler();
                    }

                }

            }
            tcb_p->leaveCriticalSection( handle );

        }

        /*
         * as Notify( task_p ).
         */
        static void Notify( task& aTask )
        {
            Notify( &aTask );
        }

        /*
         * as Notify( task_p ).
         */
        static void NotifyFromISR( task *task_p )
        {
            Notify( task_p );
        }

        /*
         * as Notify( task_p ).
         */
        static void NotifyFromISR( task& aTask )
        {
            NotifyFromISR( &aTask );
        }

        /*
         * counts up the notifications of the calling task by one.
         */
        static void NotifySelf()
        {
            /*
             * increment notification counter
             * use a core lock quickly since the runtime is very short
             */
            LockCore()
            {
                ++activeTask()->notificationCnt;
            }
            UnlockCore();

        }

        /*
         * as task_p->Suspend().
         */
        static void Suspend( task *task_p )
        {
            mC::task *tcb_p = task_p->_ocb_p;

            uint32_t handle = tcb_p->enterCriticalSection();
            {
                /*
                 * deleted or suspended tasks cannot be suspended
                 */
                if( ( tcb_p->state != mT::state::DELETED   ) &&
                    ( tcb_p->state != mT::state::SUSPENDED ) )
                {
                    /*
                     * suspend the task
                     */
                    trivialSuspend( tcb_p );
                }

            }
            tcb_p->leaveCriticalSection( handle );

        }

        /*
         * as aTask.Suspend().
         */
        static void Suspend( task& aTask )
        {
            Suspend( &aTask );
        }

        /*
         * suspends the calling task until another one resumes it.
         */
        static void SuspendSelf()
        {
            mC::task *activeTask_p = activeTask();

            uint32_t handle = activeTask_p->enterCriticalSection();
            {
                trivialSuspend( activeTask_p );
            }
            activeTask_p->leaveCriticalSection( handle );

        }

        /*
         * as task_p->Resume().
         */
        static void Resume( task *task_p )
        {
            mC::task *tcb_p = task_p->_ocb_p;

            uint32_t handle = tcb_p->enterCriticalSection();
            {
                /*
                 * only suspended or blocked tasks can be resumed
                 * a blocked task wakes up with mT::result::ABORT, since it did not get what it was waiting for
                 */
                if( tcb_p->state > mT::state::DELETED )
                {

                    if( resumeTask( tcb_p, ( tcb_p->state == mT::state::SUSPENDED ) ? mT::result::OK : mT::result::ABORT ) )
                    {
                        invokeScheduler();
                    }

                }

            }
            tcb_p->leaveCriticalSection( handle );

        }

        /*
         * as aTask.Resume().
         */
        static void Resume( task& aTask )
        {
            Resume( &aTask );
        }

        /*
         * as task_p->Resume().
         */
        static void ResumeFromISR( task *task_p )
        {
            Resume( task_p );
        }

        /*
         * as aTask.Resume().
         */
        static void ResumeFromISR( task& aTask )
        {
            ResumeFromISR( &aTask );
        }

        /*
         * enters the critical section of the calling task's own control block and
         * returns the handle for LeaveCriticalSection(). keep it short and never wait
         * inside it.
         */
        static uint32_t EnterCriticalSection()
        {
            return( activeTask()->enterCriticalSection() );
        }

        /*
         * leaves the critical section entered with EnterCriticalSection().
         */
        static void LeaveCriticalSection( uint32_t handle )
        {
            activeTask()->leaveCriticalSection( handle );
        }

        /*
         * as task_p->Dispose().
         */
        static void Dispose( task *task_p )
        {
            mC::task *tcb_p = task_p->_ocb_p;

            LockSystem()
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
                     * re-initialize task control block & unregister IRQn
                     */
                    tcb_p->dispose();

                    /*
                     * free task stack
                     */
                    if( ( ( tcb_p->create & mT::create::TASK_LAUNCH ) == 0       ) &&
                        (   tcb_p->stackMemory_p                      != nullptr ) )
                    {
                        mC::heap::memfree( tcb_p->stackMemory_p ); tcb_p->stackMemory_p = nullptr;
                    }
                    
                }

            }
            UnlockSystem();

        }

        /*
         * as aTask.Dispose().
         */
        static void Dispose( task& aTask )
        {
            Dispose( &aTask );
        }

        /*
         * as task_p->Wait( timeout ).
         */
        template<typename P, typename std::enable_if<std::is_convertible<P *, task *>::value, void>::type* = nullptr>
        static mT::result Wait( P *task_p, uint32_t timeout = mT::timeout::INFINITE )
        {
            mC::task *tcb_p        = task_p->_ocb_p;
            mC::task *activeTask_p = activeTask();

            uint32_t handle = activeTask_p->enterCriticalSection();
            {
                /*
                 * do not wait on deleted tasks
                 */
                if( tcb_p->state == mT::state::DELETED )
                {
                    activeTask_p->result = mT::result::OK;
                }
                else if( timeout == mT::timeout::NONE )
                {
                    activeTask_p->result = mT::result::TIMEOUT;
                }
                else
                {
                    pendingDelay( tcb_p->waitingList, activeTask_p, timeout, mT::state::WAIT_TASK );
                }

            }
            activeTask_p->leaveCriticalSection( handle );

            return( activeTask_p->result );
        }

        /*
         * as aTask.Wait( timeout ).
         */
        static mT::result Wait( task& aTask, uint32_t timeout = mT::timeout::INFINITE )
        {
            return( Wait( &aTask, timeout ) );
        }

        /*
         * as task_p->GetState().
         */
        static mT::state GetState( task *task_p )
        {
            return( (task_p->_ocb_p)->state );
        }

        /*
         * as aTask.GetState().
         */
        static mT::state GetState( task& aTask )
        {
            return( GetState( &aTask ) );
        }

        /*
         * with a name: sets it, as task_p->Name( name ). with nullptr: returns it, as
         * task_p->Name().
         */
        static const char *Name( [[maybe_unused]] task *task_p, [[maybe_unused]] const char name[] )
        {
        #if ( mP_SUPPORT_TASK_NAME != 0 )
            mC::task *tcb_p = task_p->_ocb_p;

            if( name != nullptr )
            {
                int32_t length = strlen( name );

                if( length > mP_SUPPORT_TASK_NAME )
                {
                    length = mP_SUPPORT_TASK_NAME;
                }

                uint32_t handle = tcb_p->enterCriticalSection();
                {
                    memcpy( tcb_p->name, name, length );
                    tcb_p->name[length] = 0;
                }
                tcb_p->leaveCriticalSection( handle );

            }
            else if( tcb_p->name[0] != 0 )
            {
                return( tcb_p->name );
            }

            return( nullptr );
        #else
            return( nullptr );
        #endif
        }

        /*
         * as task_p->GetPriority().
         */
        static uint32_t GetPriority( task *task_p )
        {
            return( getTaskPriority( task_p->_ocb_p ) );
        }

        /*
         * as aTask.GetPriority().
         */
        static uint32_t GetPriority( task& aTask )
        {
            return( GetPriority( &aTask ) );
        }

        /*
         * the priority of the calling task, as set.
         */
        static uint32_t GetOwnPriority()
        {
            return( getTaskPriority( activeTask() ) );
        }

        /*
         * as task_p->SetPriority( newPriority ).
         */
        static bool SetPriority( task *task_p, uint32_t newPriority )
        {

            if( newPriority >= PRIORITIES )
            {
                return( false );
            }

            mC::task *tcb_p = task_p->_ocb_p;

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
         * as aTask.SetPriority( newPriority ).
         */
        static bool SetPriority( task& aTask, uint32_t newPriority )
        {
            return( SetPriority( &aTask, newPriority ) );
        }

        /*
         * gives the calling task a new priority, 0 to 31, and schedules anew. false and
         * no change for 32 or more.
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
         * aborts task_p: a task that waits or is suspended resumes at once, and its
         * wait returns ABORT; a task that runs or is ready gets ABORT from its next
         * call that would make it wait. a task is aborted once - further calls change
         * nothing until it is set up anew. the task can ask with Aborted().
         */
        /*
         * NOTE
         * the abort calls are there without mP_SUPPORT_TASK_ABORT as well, so
         * code using them needs no #if of its own: Abort() and AbortSelf() do
         * nothing then, Aborted() returns false, DeferAbort() returns true and
         * RestoreAbort() does nothing
         */
        static void Abort( [[maybe_unused]] task *task_p )
        {
        #if ( mP_SUPPORT_TASK_ABORT != 0 )
            mC::task *tcb_p = task_p->_ocb_p;

            uint32_t handle = tcb_p->enterCriticalSection();
            {
                /*
                 * deleted tasks cannot be aborted
                 */
                if( tcb_p->state != mT::state::DELETED )
                {

                    if( !tcb_p->aborted )
                    {
                        tcb_p->aborted = true;

                        if( tcb_p->state >= mT::state::SUSPENDED )
                        {
                            /*
                             * task is in a suspended/delayed state
                             * and will be resumed with ABORT result
                             */
                            if( resumeTask( tcb_p, mT::result::ABORT ) )
                            {
                                invokeScheduler();
                            }

                        }
                        else
                        {
                            /*
                             * task is READY or ACTIVE and will be resumed
                             * with ABORT result the next time the task is trying
                             * to enter any suspended/delayed state
                             * (ABORT confirmation)
                             * this will only be done once!
                             */
                            tcb_p->confirm = true;
                        }

                    }

                }

            }
            tcb_p->leaveCriticalSection( handle );
        #endif
        }

        /*
         * as Abort( &aTask ).
         */
        static void Abort( task& aTask )
        {
            Abort( &aTask );
        }

        /*
         * aborts the calling task itself: the next call that would make it wait
         * returns ABORT instead.
         */
        static void AbortSelf()
        {
        #if ( mP_SUPPORT_TASK_ABORT != 0 )
            mC::task *activeTask_p = activeTask();

            LockCore()
            {

                if( !activeTask_p->aborted )
                {
                    activeTask_p->aborted =
                    activeTask_p->confirm = true;
                }

            }
            UnlockCore();
        #endif
        }

        /*
         * whether the calling task has been aborted. asking also takes back the ABORT
         * still pending for its next wait: the task knows now.
         */
        static bool Aborted()
        {
        #if ( mP_SUPPORT_TASK_ABORT != 0 )
            mC::task *activeTask_p = activeTask();
            bool      aborted;

            uint32_t handle = activeTask_p->enterCriticalSection();
            {
                aborted               = activeTask_p->aborted;
                activeTask_p->confirm = false;
            }
            activeTask_p->leaveCriticalSection( handle );

            return( aborted );
        #else
            return( false );
        #endif
        }

        /*
         * as Aborted(), for task_p.
         */
        static bool Aborted( [[maybe_unused]] task *task_p )
        {
        #if ( mP_SUPPORT_TASK_ABORT != 0 )
            mC::task *tcb_p = task_p->_ocb_p;
            bool      aborted;

            uint32_t handle = tcb_p->enterCriticalSection();
            {
                aborted        = tcb_p->aborted;
                tcb_p->confirm = false;
            }
            tcb_p->leaveCriticalSection( handle );

            return( aborted );
        #else
            return( false );
        #endif
        }

        /*
         * as Aborted(), for aTask.
         */
        static bool Aborted( task& aTask )
        {
            return( Aborted( &aTask ) );
        }

        /*
         * DeferAbort / RestoreAbort
         * a section of code that takes the ABORT of its waits itself
         *
         * code that must finish what it began, a file system say, repeats a
         * wait that ends with ABORT, and so uses up the one ABORT an abort
         * gives the task. between DeferAbort() and RestoreAbort() the abort
         * is kept for the task instead: behind RestoreAbort() the next call
         * that would suspend the task returns ABORT, as if the abort had
         * come only then.
         * DeferAbort() takes a confirmation still pending, so the waits of
         * the section do not meet it. it returns false for a task that is
         * aborted and knows about it already (Aborted(), or a wait of its
         * own that returned ABORT): such a task is left alone, and
         * RestoreAbort( false ) does nothing
         *
         * NOTE
         * both are called by the task itself, in pairs. aborted is looked at
         * without a lock: it is only ever set while the task lives, and an
         * Abort() right behind the look finds the task running and sets the
         * confirmation itself
         */
        static bool DeferAbort()
        {
        #if ( mP_SUPPORT_TASK_ABORT != 0 )
            mC::task *activeTask_p = activeTask();
            bool      deferred     = true;

            if( activeTask_p->aborted )
            {
                uint32_t handle = activeTask_p->enterCriticalSection();
                {
                    deferred              = activeTask_p->confirm;
                    activeTask_p->confirm = false;
                }
                activeTask_p->leaveCriticalSection( handle );
            }

            return( deferred );
        #else
            return( true );
        #endif
        }

        /*
         * ends the section begun with DeferAbort(); pass what DeferAbort() returned.
         */
        static void RestoreAbort( [[maybe_unused]] bool deferred )
        {
        #if ( mP_SUPPORT_TASK_ABORT != 0 )
            mC::task *activeTask_p = activeTask();

            if( ( deferred ) && ( activeTask_p->aborted ) )
            {
                uint32_t handle = activeTask_p->enterCriticalSection();
                {
                    activeTask_p->confirm = true;
                }
                activeTask_p->leaveCriticalSection( handle );
            }
        #endif
        }

        /*
         * Monitor / MonitorSelf / Alive / AllAlive / Missing
         * a task that blocks for good, noticed by the one task that asks
         *
         * a monitored task reports with Alive() at points of its own choosing.
         * the receiver, as a rule a watchdog task, asks with AllAlive() at
         * regular intervals whether all monitored tasks have reported: then
         * the next round begins. a round that stays open too long means that
         * a task hangs. how long is too long, and what happens then, is up to
         * the receiver alone: the kernel only counts, it knows no time, no
         * deadline and no reaction.
         * no call of the kernel reports for a task. a task that waits with a
         * timeout for something that never comes returns from its wait
         * regularly and would count as alive. so the task reports in a loop
         * whose wait may last as long as it likes, and deliberately not where
         * its wait has to end within the deadline.
         * Missing() tells whether the given task is monitored and has not
         * reported in the running round - with mP_ENABLE_MONITOR_ANALYSIS
         * only, false otherwise. that means something while the round runs,
         * behind a false of AllAlive(): right behind a true every monitored
         * task is missing until it reports again
         *
         * NOTE
         * one receiver: AllAlive() begins the next round as a side effect,
         * like Aborted() clears the confirmation, and a second task asking
         * takes the rounds away from the first. the end of a task ends its
         * monitoring, Abort() leaves it alone. a monitored task is switched
         * off before it is suspended, or it counts as hanging. not for an
         * ISR: Alive() reports the running task, in an ISR that is the one
         * interrupted.
         * without mP_SUPPORT_TASK_MONITOR the calls are there all the same:
         * Monitor(), MonitorSelf() and Alive() do nothing, AllAlive() returns
         * true, so a receiver keeps reloading as without a monitor
         */
        static void Monitor( [[maybe_unused]] task *task_p, [[maybe_unused]] bool on )
        {
        #if ( mP_SUPPORT_TASK_MONITOR != 0 )
            mC::task *tcb_p = task_p->_ocb_p;

            LockScheduler()
            {
                /*
                 * deleted tasks cannot be monitored: no end of the task would
                 * switch the monitor off again. switching off always works
                 */
                if( ( !on ) || ( tcb_p->state != mT::state::DELETED ) )
                {
                    tcb_p->monitor( on );
                }

            }
            UnlockScheduler();
        #endif
        }

        /*
         * as Monitor( &aTask, on ).
         */
        static void Monitor( task& aTask, bool on )
        {
            Monitor( &aTask, on );
        }

        /*
         * switches the monitoring of the calling task on or off.
         */
        static void MonitorSelf( [[maybe_unused]] bool on = true )
        {
        #if ( mP_SUPPORT_TASK_MONITOR != 0 )
            mC::task *activeTask_p = activeTask();

            LockScheduler()
            {
                activeTask_p->monitor( on );
            }
            UnlockScheduler();
        #endif
        }

        /*
         * the calling task reports for the running round.
         */
        static void Alive()
        {
        #if ( mP_SUPPORT_TASK_MONITOR != 0 )
            mC::task *activeTask_p = activeTask();

            LockScheduler()
            {
                activeTask_p->report();
            }
            UnlockScheduler();
        #endif
        }

        /*
         * true when every monitored task has reported in the running round; then the
         * next round begins. one receiver only.
         */
        static bool AllAlive()
        {
        #if ( mP_SUPPORT_TASK_MONITOR != 0 )
            bool alive;

            LockScheduler()
            {
                alive = mC::task::allReported();
            }
            UnlockScheduler();

            return( alive );
        #else
            return( true );
        #endif
        }

        /*
         * whether task_p is monitored and has not reported in the running round; with
         * mP_ENABLE_MONITOR_ANALYSIS only, false otherwise.
         */
        static bool Missing( [[maybe_unused]] task *task_p )
        {
        #if ( mP_ENABLE_MONITOR_ANALYSIS != 0 )
            mC::task *tcb_p = task_p->_ocb_p;
            bool      missing;

            LockScheduler()
            {
                missing = tcb_p->missing();
            }
            UnlockScheduler();

            return( missing );
        #else
            return( false );
        #endif
        }

        /*
         * as Missing( &aTask ).
         */
        static bool Missing( task& aTask )
        {
            return( Missing( &aTask ) );
        }

        /*
         * as task_p->GetFreeStack().
         */
        static size_t GetFreeStack( task *task_p )
        {
            return( getFreeStack( task_p->_ocb_p ) );
        }

        /*
         * as aTask.GetFreeStack().
         */
        static size_t GetFreeStack( task& aTask )
        {
            return( GetFreeStack( &aTask ) );
        }

        /*
         * the least free stack the calling task has had so far, in 32-bit words; 0
         * with mP_ENABLE_STACK_ANALYSIS 0.
         */
        static size_t GetOwnFreeStack()
        {
            return( getFreeStack( activeTask() ) );
        }

        /*
         * hands the processor to the next ready task of the same priority, if there
         * is one; otherwise returns at once.
         */
        static void Yield()
        {
            yieldTask();
        }

        /*
         * lets the ready tasks run first that are more urgent than deferPriority: the
         * calling task steps down to deferPriority for one round of scheduling and
         * then runs at its own priority again.
         */
        static void Defer( uint32_t deferPriority = mP_DEFAULT_TASK_PRIORITY )
        {
            deferTask( deferPriority );
        }

    public:
        /*
         * creates a task on the heap and starts it, as the constructor does, and
         * returns it; Delete() takes it away again. see the full form below.
         */
        static task *Run( worker_t worker, mT::create create = mT::create::NONE )
        {
            return( Run( std::move( worker ), nullptr, mP_DEFAULT_TASK_PRIORITY, mP_DEFAULT_STACK_SIZE, create ) );
        }

        /*
         * see the full form below.
         */
        static task *Run( worker_t worker, uint32_t priority, mT::create create = mT::create::NONE )
        {
            return( Run( std::move( worker ), nullptr, priority, mP_DEFAULT_STACK_SIZE, create ) );
        }

        /*
         * see the full form below.
         */
        static task *Run( worker_t worker, uint32_t priority, size_t stackSize, mT::create create = mT::create::NONE )
        {
            return( Run( std::move( worker ), nullptr, priority, stackSize, create ) );
        }

        /*
         * see the full form below.
         */
        template<typename V, typename std::enable_if<( std::is_pointer<V>::value || std::is_null_pointer<V>::value ) &&
                                                       std::is_convertible<V, void *>::value, void>::type* = nullptr>
        static task *Run( worker_t worker, V arg_p, mT::create create = mT::create::NONE )
        {
            return( Run( std::move( worker ), arg_p, mP_DEFAULT_TASK_PRIORITY, mP_DEFAULT_STACK_SIZE, create ) );
        }

        /*
         * see the full form below.
         */
        template<typename V, typename std::enable_if<( std::is_pointer<V>::value || std::is_null_pointer<V>::value ) &&
                                                       std::is_convertible<V, void *>::value, void>::type* = nullptr>
        static task *Run( worker_t worker, V arg_p, uint32_t priority, mT::create create = mT::create::NONE )
        {
            return( Run( std::move( worker ), arg_p, priority, mP_DEFAULT_STACK_SIZE, create ) );
        }

        /*
         * creates a task on the heap - the static part, or the dynamic part with
         * create::SHORT_LIVED - and sets it up as task( worker, arg_p, priority,
         * stackSize, create ) does. returns the new task; Delete() destroys it.
         */
        static task *Run( worker_t worker, void *arg_p, uint32_t priority, size_t stackSize, mT::create create = mT::create::NONE )
        {
            task *task_p;

            /*
             * create a new task
             */
            if( ( create & mT::create::SHORT_LIVED ) == 0 )
            {
                task_p = (task *) mC::heap::staticalloc( sizeof( task ) );
            }
            else
            {
                task_p = (task *) mC::heap::memalloc( sizeof( task ) );
            }

            new( task_p ) task( std::move( worker ), arg_p, priority, stackSize, create );

            return( task_p );
        }

        /*
         * destroys a task made by Run(): ends it and gives its memory back.
         *
         * WARNING
         * only for a task that has ended or never started, see Dispose()
         */
        static void Delete( task *task_p )
        {
            task_p->~task();
            mC::heap::memfree( task_p );
        }

        /*
         * a task that has always ended already and never runs: a placeholder for a
         * task pointer that has nothing to run. Wait() on it returns OK at once,
         * GetState() returns DELETED.
         */
        static task *Completed()
        {
            static task completed;
            return( &completed );
        }

        /*
         * all task handles of the system, nullptr with mP_ENABLE_TASK_LIST 0.
         *
         * WARNING
         * only while the scheduler is locked - the list changes with every task that
         * is created or destroyed.
         */
        static dll::list<task> *List()
        {
        #if ( mP_ENABLE_TASK_LIST != 0 )
            return( &_tasklist );
        #else
            return( nullptr );
        #endif
        }

        /*
         * how many task handles exist, 0 with mP_ENABLE_TASK_LIST 0.
         */
        static size_t Count()
        {
        #if ( mP_ENABLE_TASK_LIST != 0 )
            return( _taskCount );
        #else
            return( 0 );
        #endif
        }

    public:
    #if ( mP_SUPPORT_TASK_STORAGE != 0 )
        /*
         * storage<T> - data of type T kept per task (mP_SUPPORT_TASK_STORAGE)
         *
         * every task holds at most one T for each type T. the first handle to it
         * creates it, value-initialized (a scalar starts at 0); every further handle
         * of the same type for the same task reaches the same T. it lives until the
         * last handle to it is gone, and at the latest until the task is disposed.
         * it is not locked: the task and whoever else holds a handle agree on who
         * touches it when.
         */
        template<typename T>
        class storage
        {
            public:
                /*
                 * a handle to the T of the calling task.
                 */
                storage()
                    : storage( activeTask() )
                {
                }

                /*
                 * a handle to the T of the task given.
                 */
                storage( const task& task )
                    : storage( task._ocb_p )
                {
                }

                /*
                 * a handle to the T of the task given.
                 */
                storage( const task *task_p )
                    : storage( task_p->_ocb_p )
                {
                }

                ~storage()
                {
                    LockScheduler()
                    {

                        if( --_entry_p->referenceCnt == 0 )
                        {
                            _entry_p->Remove(); dispose( _entry_p );
                        }

                    }
                    UnlockScheduler();
                }

                storage( const storage& other )
                    : _entry_p( other._entry_p )
                {

                    LockScheduler()
                    {
                        ++_entry_p->referenceCnt;
                    }
                    UnlockScheduler();

                }

                storage( storage&& other )
                    : storage( other )
                {
                }

                const storage& operator = ( storage other )
                {
                    entry_t *swap_p = _entry_p;
                    _entry_p        = other._entry_p;
                    other._entry_p  = swap_p;

                    return( *this );
                }

            public:
                /*
                 * the T this handle reaches; also through * and ->.
                 */
                T *get() const
                {
                    return( &_entry_p->data );
                }

                T& operator * () const
                {
                    return( _entry_p->data );
                }

                T *operator -> () const
                {
                    return( &_entry_p->data );
                }

                operator bool () const
                {
                    return( _entry_p != nullptr );
                }

                bool operator == ( const void *p ) const
                {
                    return( (const void *) &_entry_p->data == p );
                }

                bool operator != ( const void *p ) const
                {
                    return( (const void *) &_entry_p->data != p );
                }

            private:
                struct entry_t: public mC::storage_t
                {
                    T data;
                };

            private:
                static inline const char  _type = 0;    // the address identifies T
                entry_t                  *_entry_p;

            private:
                storage( mC::task *task_p )
                {

                    LockScheduler()
                    {
                        mC::storage_t *entry_p;

                        for( entry_p = task_p->storageList.GetHead(); entry_p != nullptr;
                             entry_p = task_p->storageList.GetNext( entry_p ) )
                        {

                            if( entry_p->type_p == &_type )
                            {
                                break;
                            }

                        }

                        if( _entry_p = (entry_t *) entry_p; _entry_p == nullptr )
                        {

                            if( ( task_p->mC::object::create & mT::create::SHORT_LIVED ) == 0 )
                            {
                                _entry_p = (entry_t *) mC::heap::staticalloc( sizeof( entry_t ) );
                            }
                            else
                            {
                                _entry_p = (entry_t *) mC::heap::memalloc( sizeof( entry_t ) );
                            }

                            new ( _entry_p ) entry_t();    // value-initialized: a scalar T starts at 0, not at garbage

                            _entry_p->type_p       = &_type;
                            _entry_p->referenceCnt = 0;
                            _entry_p->dispose_p    = &dispose;

                            task_p->storageList.AddTail( _entry_p );
                        }

                        ++_entry_p->referenceCnt;
                    }
                    UnlockScheduler();

                }

                static void dispose( void *entry_p )
                {
                    entry_t *e_p = (entry_t *) entry_p;

                    e_p->~entry_t(); mC::heap::memfree( e_p );
                }

        };
    #endif  // ( mP_SUPPORT_TASK_STORAGE != 0 )

    private:
        mP_INLINE
        void execute( void *arg_p )
        {
            (this->_ocb_p)->worker( this, arg_p );
        }

    private:
/*
 * obsolete, but kept here because it could be useful some time
        mP_INLINE
        static uint32_t nextPowerOf2( uint32_t n )
        {
            --n;
            n |= n >> 1;   // Divide by 2^k for consecutive doublings of k up to 32,
            n |= n >> 2;   // and then or the results.
            n |= n >> 4;
            n |= n >> 8;
            n |= n >> 16;

            return( ++n );
        };
*/
        /*
         * list of all created tasks
         */
    #if ( mP_ENABLE_TASK_LIST != 0 )
        inline static dll::list<task> _tasklist;
        inline static uint32_t        _taskCount = 0;
    #endif

    private:
        [[noreturn]] static void taskEntry( task *task_p, void *arg_p )
        {
            /*
             * execute the task
             */
            task_p->execute( arg_p );

            /*
             * delete the task if it ever returns
             */
            task_p->Dispose();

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

