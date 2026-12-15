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
 * microPlasma LEVEL 5: mP::object
 *
 ******************************************************************************/
#ifndef __mP_object_HPP__
#define __mP_object_HPP__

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
 * global types
 *******************************************************************************
 */

/**
 * global constants
 *******************************************************************************
 */
const IRQn_Type IRQn_ALL = (IRQn_Type) -1;

/**
 * global macros
 *******************************************************************************
 */

/*
 * mP_COPY_SWAP( Derived, Core )
 *
 * generates the copy-and-swap operator= and a friend swap for a handle class
 * that derives from object<Core>. centralizes the boilerplate that would
 * otherwise be duplicated in every handle class (lock, task, mailbox, ...).
 *
 * the operator= takes its argument by value of the derived type, so the
 * derived destructor (and thus release()) runs when the parameter leaves
 * scope. swap delegates to object<Core>::swap, which is sufficient because
 * handle classes carry no per-handle state of their own (all state lives in
 * the OCB pointed to by _ocb_p).
 *
 * use:
 *     class lock final: public object<mC::object>
 *     {
 *         mP_COPY_SWAP( lock, mC::object )
 *         ...
 *     };
 */
#define mP_COPY_SWAP( Derived, Core )                                          \
    public:                                                                    \
        const Derived& operator = ( Derived other )                            \
        {                                                                      \
            swap( *this, other );                                              \
            return( *this );                                                   \
        }                                                                      \
                                                                               \
        friend void swap( Derived& first, Derived& second )                    \
        {                                                                      \
            using std::swap;                                                   \
            swap( (object<Core>&) first, (object<Core>&) second );             \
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
template<class T>
class object: protected mC::microCore
{
    public:
        static_assert( std::is_base_of<mC::object, T>::value, "mP::object<T>: T must be inherited from mC::object" );

        /*
         * creates the control block of a new object. create::NONE takes it from the
         * static part of the heap, for objects that live as long as the system;
         * create::SHORT_LIVED from the dynamic part, for objects that come and go.
         */
        object( mT::create create )
        {

            if( ( create & mT::create::SHORT_LIVED ) == 0 )
            {
                _ocb_p = (T *) staticalloc( sizeof( T ) );
            }
            else
            {
                _ocb_p = (T *) memalloc( sizeof( T ) );
            }

            new ( _ocb_p ) T( (uint32_t) create );

            ++_ocb_p->referenceCnt;
        }

        /*
         * a copy of a handle is a second handle to the same object, not a new object.
         * the object lives until its last handle is gone; then it is disposed.
         */
        object( const object& other )
        {

            LockScheduler()
            {
                _ocb_p = other._ocb_p;
                ++_ocb_p->referenceCnt;
            }
            UnlockScheduler();

        }

        object( object&& other ): object( other )
        {
        }

        /*
         * Assignment operators are deleted on the base class by design.
         *
         * Each derived class must implement its own operator= following the
         * copy-and-swap idiom demonstrated in mP::lock, mP::task, mP::timer:
         *
         *     const Derived& operator = ( Derived other )
         *     {
         *         swap( *this, other );
         *         return( *this );
         *     }
         *
         * The by-value parameter must be of the *derived* type so that its
         * destructor (which calls release() and thus decrements the OCB's
         * reference count) is invoked when the parameter leaves scope.
         *
         * A base-class operator= with an object<T> by-value parameter would
         * slice derived instances and leak reference counts, because
         * ~object<T>() is intentionally empty (release() can only be called
         * from derived destructors where virtual dispatch still reaches the
         * derived Dispose()).
         */
        object& operator = ( const object&  ) = delete;
        object& operator = (       object&& ) = delete;

        const object& operator = ( object other ) = delete;

        friend void swap( object& first, object& second )
        {
            using std::swap;

            LockScheduler()
            {
                swap( first._ocb_p, second._ocb_p );
            }
            UnlockScheduler();

        }

        virtual ~object()
        {
        }

        /*
         * releases what the object holds and resumes every task waiting on it with
         * DELETED. the kernel calls it when the last handle goes, and an object calls
         * it itself when it is set up anew with operator (). each primitive implements
         * its own; the base does nothing.
         */
        virtual void Dispose()
        {
        }

        /*
         * registers an interrupt that uses this object through its FromISR functions.
         * from then on the critical section of the object also disables that
         * interrupt (and only that one) in the NVIC, instead of raising BASEPRI over
         * all of them - the targeted interrupt masking of the user manual.
         *
         * register the interrupt before it can fire into the object. with
         * mP_NVIC_MAX_IxER 0 every interrupt of one object must lie in the same group
         * of 32 (IRQn 0..31, 32..63, ...): the last registration selects the group.
         */
        void RegisterIRQn( IRQn_Type irqn )
        {

            Lock();
            {
            #if ( mP_NVIC_MAX_IxER == 0 )
                _ocb_p->nvicISER_p = &NVIC->ISER[irqn >> 5];
                _ocb_p->nvicICER_p = &NVIC->ICER[irqn >> 5];
                _ocb_p->ICER      |= ( (uint32_t) 0x1 << ( irqn & 0x1f ) );
            #else
                _ocb_p->ICER[irqn >> 5] |= ( (uint32_t) 0x1 << ( irqn & 0x1f ) );
            #endif

                _ocb_p->interrupts = true;
            }
            Unlock();

        }

        /*
         * registers several interrupts at once, as RegisterIRQn( irqn ) each.
         */
        template<typename... IRQn>
        void RegisterIRQn( IRQn_Type irqn, IRQn... interrupts )
        {
            RegisterIRQn( irqn );
            RegisterIRQn( interrupts... );
        }

        /*
         * takes an interrupt off the object again; IRQn_ALL, the default, takes all of
         * them. once none is left, the critical section of the object no longer
         * touches the NVIC.
         */
        void UnregisterIRQn( IRQn_Type irqn = IRQn_ALL )
        {
            unregisterIRQn( irqn );
        }

        /*
         * takes several interrupts off at once, as UnregisterIRQn( irqn ) each.
         */
        template<typename... IRQn>
        void UnregisterIRQn( IRQn_Type irqn, IRQn... interrupts )
        {
            unregisterIRQn( irqn );
            UnregisterIRQn( interrupts... );
        }

        /*
         * enters the critical section of the object - the same one its own functions
         * use - and returns the handle LeaveCriticalSection() needs. inside it no task
         * and no registered interrupt can touch the object. keep it short and never
         * wait inside it. the sections nest; leave them in reverse order.
         */
        mP_INLINE
        uint32_t EnterCriticalSection()
        {
            return( _ocb_p->enterCriticalSection() );
        }

        /*
         * leaves the critical section entered with the handle EnterCriticalSection()
         * returned.
         */
        mP_INLINE
        void LeaveCriticalSection( uint32_t handle )
        {
            _ocb_p->leaveCriticalSection( handle );
        }

        /*
         * makes the critical section of the object lock up to mP_NVIC_HIGHEST_PRIORITY
         * instead of mP_NVIC_SYSTEM_PRIORITY. needed when the object is used from ISRs
         * of more than one priority: otherwise the more urgent ISR can interrupt the
         * less urgent one in the middle of an operation on the object.
         */
        mP_INLINE
        void EnableCoreLock()
        {
            _ocb_p->enableCoreLock();
        }

        /*
         * returns the critical section of the object to the default,
         * mP_NVIC_SYSTEM_PRIORITY.
         */
        mP_INLINE
        void DisableCoreLock()
        {
            _ocb_p->disableCoreLock();
        }

        /*
         * takes the object as a recursive lock with priority inheritance, as
         * mP::lock does: returns when the calling task owns it, never otherwise -
         * there is no timeout. a task that already owns it only counts up.
         *
         * the lock is broken when its owner is blocked and another task asks for it,
         * see mP::lock. only an object created with mC::create::mutex is kept, with
         * mP_SUPPORT_MUTEX 1. a cycle of locks between two tasks stops the scheduler.
         */
        mP_INLINE
        void Lock()
        {
            mC::task *activeTask_p = activeTask();
            bool      locked;

            do
            {
                locked = true;

                LockScheduler()
                {

                    if( _ocb_p->mC::object::owner_p == nullptr )
                    {
                        /*
                         * the active task is owning this object
                         */
                        _ocb_p->mC::object::owner_p = activeTask_p;
                    }
                    else if( _ocb_p->mC::object::owner_p == activeTask_p )
                    {
                        /*
                         * the active task is recursively locking this object
                         */
                        ++_ocb_p->mC::object::recursionCnt;
                    }
                    else
                    {
                        /*
                         * the active task is blocked by this object
                         */
                        activeTask_p->blocker_p = _ocb_p;

                        /*
                         * invoke the scheduler
                         * invokation will happen after the scheduler is unlocked
                         */
                        invokeScheduler();

                        /*
                         * notify the task that the lock has not been locked so a retry is initiated
                         */
                        locked = false;
                    }

                }
                UnlockScheduler();

                /*
                 * task scheduling happens here
                 *****************************************************************************
                 * the currently running task will only enter the following lines of code
                 * once the object was unlocked by the owning task. At this point it is known
                 * that the active task is the highest priority ready task in the system.
                 */

            }
            while( !locked );

        }

        /*
         * gives back one Lock() of the calling task; the object is free again when
         * every Lock() is given back. a task that does not own the object changes
         * nothing.
         */
        mP_INLINE
        void Unlock()
        {
            mC::task *activeTask_p = activeTask();

            /*
             * make sure to only allow the owner to enter this function
             */
            if( activeTask_p != _ocb_p->mC::object::owner_p )
            {
                return;
            }

            LockScheduler()
            {

                if( _ocb_p->mC::object::recursionCnt == 0 )
                {
                    /*
                     * nobody owns this object anymore
                     */
                    _ocb_p->mC::object::owner_p = nullptr;

                    /*
                     * If a higher-priority task is waiting for this lock,
                     * invoke the scheduler.
                     *
                     * Normally activeTask_p->actualPriority == activePriority(),
                     * because the active task runs at its own priority.
                     *
                     * The condition becomes true only via the scheduler's
                     * priority-inheritance chain-walk (see microPlasma.cpp
                     * Scheduler()): when a high-priority task W is ready and
                     * waiting on this lock, the chain-walk activates the lock
                     * holder H instead of W, so that H can release the lock.
                     * In that case activeTask_p is H (low prio, e.g. 10),
                     * but activePriority was set by the scheduler to W's
                     * priority (e.g. 3). So here:
                     *
                     *     activeTask_p->actualPriority (10) > activePriority() (3)  -> true
                     *
                     * meaning: "I am only running because a higher-priority
                     * task is waiting on me." After releasing the lock the
                     * waiter should run -> trigger the scheduler.
                     *
                     * If no higher-priority waiter exists (normal case), the
                     * condition is false and the scheduler call is skipped.
                     */
                    if( activeTask_p->actualPriority > activePriority() )
                    {
                        invokeScheduler();
                    }

                }
                else
                {
                    --_ocb_p->mC::object::recursionCnt;
                }

            }
            UnlockScheduler();

        }

        /*
         * the control block behind the handle - the kernel's own data structure.
         *
         * WARNING
         * experts only: nothing in it is part of the interface, and changing it
         * bypasses every lock of the kernel.
         */
        T *OCB()
        {
            return( _ocb_p );
        }

    protected:
        T *_ocb_p;

    protected:
        object( T *ocb_p )
        {
            _ocb_p = ocb_p;
            new ( _ocb_p ) T( ocb_p->create );

            ++_ocb_p->referenceCnt;
        }

        /*
         * creates the control block in memory the derived object holds itself,
         * see mC::embedded: nothing comes from the heap. the derived destructor
         * calls release( true )
         */
        object( mC::embedded<T>& memory )
        {
            _ocb_p = new ( memory.block ) T( (uint32_t) mT::create::NONE );

            ++_ocb_p->referenceCnt;
        }

        /*
         * WARNING
         * MUST (ONLY) be called from destructor of derived classes. inPlace for a
         * control block in the object itself (see mC::embedded): it is destroyed,
         * but not given back to the heap
         */
        void release( bool inPlace = false )
        {
            T        *ocb_p;
            uint32_t  referenceCnt;

            LockScheduler()
            {
                ocb_p = _ocb_p;

                if( referenceCnt = --ocb_p->referenceCnt; referenceCnt == 0 )
                {
                    /*
                     * dispose object if this is the last reference
                     */
                    Dispose();
                }

            }
            UnlockScheduler();

            /*
             * delayed destruction, so it will not happen during locked scheduler
             */
            if( referenceCnt == 0 )
            {
                ocb_p->~T();

                if( !inPlace )
                {
                    memfree( ocb_p );
                }

            }

        }

        mP_INLINE
        static void prioritySuspend( dll::list<mC::task>& list, mC::task *task_p, mT::state state )
        {

            if( !confirmAbort( task_p ) )
            {
                suspendTask( task_p, state );
                insertByPriority( list, task_p );
                invokeScheduler();
            }

        }

        mP_INLINE
        static void trivialSuspend( mC::task *task_p, mT::state state = mT::state::SUSPENDED )
        {

            if( !confirmAbort( task_p ) )
            {

                if( suspendTask( task_p, state ) )
                {
                    invokeScheduler();
                }

            }

        }

        mP_INLINE
        static void priorityDelay( dll::list<mC::task>& list, mC::task *task_p, uint32_t timeout, mT::state state )
        {

            if( !confirmAbort( task_p ) )
            {
                delayTask( task_p, timeout, state );                    // remember: delayTask also handles infinite timeouts
                insertByPriority( list, task_p );
                invokeScheduler();
            }

        }

        mP_INLINE
        static void pendingDelay( dll::list<mC::task>& list, mC::task *task_p, uint32_t timeout, mT::state state )
        {

            if( !confirmAbort( task_p ) )
            {
                delayTask( task_p, timeout, state );                    // remember: delayTask also handles infinite timeouts
                list.AddTail( task_p );
                invokeScheduler();
            }

        }

        /*
         * the waiting part of an operation, called instead of inlined: waits on
         * list in the order of the priorities for what is left of timeout since
         * begin, or ends with TIMEOUT when nothing is left. runs under the lock of
         * the operation
         */
        mP_NOINLINE
        static void priorityTimeout( dll::list<mC::task>& list, mC::task *task_p, uint32_t timeout, uint32_t begin, mT::state state )
        {
            uint32_t total = ( timeout != mT::timeout::INFINITE ) ? getTicks() - begin : 0;

            if( timeout > total )
            {
                priorityDelay( list, task_p, timeout - total, state );
            }
            else
            {
                /*
                 * waiting not successful
                 */
                task_p->result = mT::result::TIMEOUT;
            }

        }

        /*
         * as priorityTimeout(), waiting at the end of list
         */
        mP_NOINLINE
        static void pendingTimeout( dll::list<mC::task>& list, mC::task *task_p, uint32_t timeout, uint32_t begin, mT::state state )
        {
            uint32_t total = ( timeout != mT::timeout::INFINITE ) ? getTicks() - begin : 0;

            if( timeout > total )
            {
                pendingDelay( list, task_p, timeout - total, state );
            }
            else
            {
                /*
                 * waiting not successful
                 */
                task_p->result = mT::result::TIMEOUT;
            }

        }

        /*
         * the waking part of an operation, called instead of inlined: the most
         * urgent task waiting on the component retries, and its watchers are
         * told. runs under the lock of the operation
         */
        mP_NOINLINE
        static void retryTask( mC::component& c )
        {

            if( resumeTask( c, mT::result::RETRY ) )
            {
                invokeScheduler();
            }

        }

        /*
         * the same for a list of its own, which nobody watches: the senders of a
         * mailbox, the pushers of a stack
         */
        mP_NOINLINE
        static void retryTask( dll::list<mC::task>& list )
        {

            if( resumeTask( list, mT::result::RETRY ) )
            {
                invokeScheduler();
            }

        }

        /*
         * every task waiting on the component retries, and its watchers are told
         */
        mP_NOINLINE
        static void retryTasklist( mC::component& c )
        {

            if( resumeTasklist( c, mT::result::RETRY ) )
            {
                invokeScheduler();
            }

        }

        mP_INLINE
        static void trivialDelay( mC::task *task_p, uint32_t timeout, mT::state state = mT::state::DELAYED )
        {

            if( !confirmAbort( task_p ) )
            {
                delayTask( task_p, timeout, state );                    // remember: delayTask also handles infinite timeouts
                invokeScheduler();
            }

        }

        mP_INLINE
        static void trivialDelayUntil( mC::task *task_p, uint32_t waketime, mT::state state = mT::state::DELAYED )
        {

            if( !confirmAbort( task_p ) )
            {
                delayTaskUntil( task_p, waketime, state );
                invokeScheduler();
            }

        }

    private:
        mP_INLINE
        static bool confirmAbort( [[maybe_unused]] mC::task *task_p )
        {
        #if ( mP_SUPPORT_TASK_ABORT != 0 )
            if( task_p->confirm )
            {
                task_p->confirm = false;
                task_p->result  = mT::result::ABORT;

                return( true );
            }
        #endif

            return( false );
        }

        void unregisterIRQn( IRQn_Type irqn )
        {

            Lock();
            {

                if( irqn != IRQn_ALL )
                {
                #if ( mP_NVIC_MAX_IxER == 0 )
                    _ocb_p->ICER &= (uint32_t) ~( (uint32_t) 0x1 << ( irqn & 0x1f ) );

                    if( _ocb_p->ICER == 0 )
                    {
                        _ocb_p->interrupts = false;
                    }
                #else
                    _ocb_p->ICER[irqn >> 5] &= (uint32_t) ~( (uint32_t) 0x1 << ( irqn & 0x1f ) );

                    if( mP_ALL_ZERO<uint32_t, mP_NVIC_MAX_IxER>::check( _ocb_p->ICER ) )
                    {
                        /*
                         * minor optimization for objects not using interrupts
                         */
                        _ocb_p->interrupts = false;
                    }
                #endif
                }
                else
                {
                    _ocb_p->interrupts = false;

                #if ( mP_NVIC_MAX_IxER == 0 )
                    _ocb_p->ICER = 0;
                #else
                    mP_INIT_ARRAY<uint32_t, mP_NVIC_MAX_IxER, 0>::execute( _ocb_p->ICER );
                #endif
                }

            }
            Unlock();

        }

        void unregisterIRQn() { }   // needed for template recursion
        void RegisterIRQn()   { }   // needed for template recursion
};

/*
 * lock - a recursive mutual exclusion object with priority inheritance
 *
 * Lock() does NOT suspend the caller. it records the blocking object in the
 * task and spins in a retry loop while staying READY; the scheduler then
 * refuses to activate that task and activates the OWNER instead, accounting
 * the run at the WAITING task priority. the low priority owner therefore runs
 * with the high priority waiter urgency until it releases - priority
 * inheritance without ever changing the priority of a task.
 *
 * consequences worth knowing:
 *   - there is no timeout. Lock() returns when it has the object, never
 *     otherwise. use mP::mutexslim if you need one.
 *   - the wait is bounded by how long the owner holds the object, because the
 *     owner is the one being run.
 *   - a cyclic lock dependency between two tasks stops the scheduler. that is
 *     deliberate, see the user manual.
 *
 * BREAKING THE LOCK IS A FEATURE
 *
 * the scheduler BREAKS the lock when its owner is blocked and another task
 * asks for it. mP_SUPPORT_MUTEX makes no difference here: the switch only
 * decides whether an mP::mutex is kept. that is not a limitation to work
 * around - it is what lets a task decide something atomically and then block
 * on the result without holding anybody up.
 *
 * the receiving side:
 *
 *     _mqttQ.Lock();      // broken as soon as Receive() below blocks
 *     {
 *         if( _state.IsMasked( MQTT_ACTIVE, MQTT_ACTIVE | MQTT_LOST ) )
 *         {
 *             mqttrcv_t rcv;
 *
 *             if( _mqttQ.Receive( rcv, tmo ) == mT::result::OK )
 *             {
 *                 ...
 *             }
 *
 *         }
 *
 *     }
 *     _mqttQ.Unlock();
 *
 * and its counterpart in another task:
 *
 *     _mqttQ.Lock();
 *     {
 *         _state -= ( MQTT_ACTIVE | MQTT_LOST );   // clear the states AND
 *         _mqttQ.Abort();                          // abort the receiver
 *     }
 *     _mqttQ.Unlock();
 *
 * the lock makes "test the flags" and "enter Receive()" one indivisible step
 * against the second task, so the receiver can never miss a state change that
 * falls between the test and the wait. once it is genuinely waiting the lock
 * has done its job and is released for free - and that release is precisely
 * what lets the other task get in and abort it.
 *
 * had the lock survived the block, the second task would be waiting behind a
 * receiver that is waiting for the second task.
 *
 * WHEN A LOCK IS NOT ENOUGH
 *
 * a lock protects a sequence that does not block. if the protected state must
 * stay protected WHILE you wait - you hold it, then send into a full queue,
 * then block - a lock cannot do that, because it is gone the moment you
 * block. that is what mP::mutex is for.
 */
class lock final: public object<mC::object>
{
    public:
        /*
         * creates a new lock - recursive, with priority inheritance and without a
         * timeout; Lock() and Unlock() are those of mP::object. create::SHORT_LIVED
         * for a lock that does not live as long as the system.
         */
        lock( mT::create create = mT::create::NONE ): object<mC::object>( create )
        {
        }

        ~lock()
        {
            object<mC::object>::release();
        }

        lock( const lock& other ): object<mC::object>( other )
        {
        }

        lock( lock&& other ): lock( other )
        {
        }

        /*
         * copy-and-swap idiom for handle assignment
         */
        mP_COPY_SWAP( lock, mC::object )

};

/**
 * class inline functions
 *******************************************************************************
 */

/**
 * namespace end
 *******************************************************************************
 */
};  // namespace mP
};  // namespace microPlasma

#endif

