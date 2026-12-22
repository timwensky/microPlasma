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
 * microPlasma LEVEL 7: mP::stack
 *
 ******************************************************************************/
#ifndef __mP_stack_HPP__
#define __mP_stack_HPP__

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
 * stack - a bounded LIFO of objects
 *
 * the counterpart to mP::queue: Pop() returns the most recently pushed item.
 * the capacity is fixed at construction.
 *
 * producers and consumers wait in SEPARATE lists, so a Push() wakes a Pop()
 * waiter and a Pop() wakes a Push() waiter without either side disturbing the
 * other.
 */
template<class T, class A = void>
class stack;

template<class T>
class stack<T, void>: public object<mC::stack<T>>
{
    private:
        using Self = stack;
        using Core = mC::stack<T>;

    public:
        /*
         * creates a stack without memory; set it up with operator () before its first
         * use.
         */
        stack( mT::create create = mT::create::NONE ): object<Core>( create )
        {
        }

        /*
         * creates a stack for size items with their memory.
         */
        stack( size_t size, mT::create create = mT::create::NONE ): object<Core>( create )
        {
            /*
             * initialize the stack
             */
            initialize( size );
        }

        ~stack()
        {
            object<Core>::release();
        }

        stack( const stack& other ): object<Core>( other )
        {
        }

        stack( stack&& other ): stack( other )
        {
        }

        /*
         * copy-and-swap idiom for handle assignment
         */
        mP_COPY_SWAP( Self, Core )

        /*
         * sets the stack up anew: Dispose() - waiting tasks get DELETED, the items are
         * destroyed - then memory for size items.
         */
        void operator () ( size_t size )
        {

            LockScheduler()
            {
                /*
                 * delete the stack
                 */
                Dispose();

                /*
                 * initialize the stack
                 */
                initialize( size );
            }
            UnlockScheduler();

        }

        /*
         * as Push( *item_p, timeout ).
         */
        mP_INLINE
        mT::result Push( const T *item_p, uint32_t timeout = mT::timeout::INFINITE )
        {
            return( Push( *item_p, timeout ) );
        }

        /*
         * puts a copy of item on top - moved in, if it can be - and resumes the most
         * urgent task waiting in Pop(). waits while the stack is full; returns at once
         * if there is room. waiting tasks are served in the order of their priority.
         *   OK       the item is on the stack
         *   TIMEOUT  no room within timeout ticks; with timeout NONE at once if full
         *   ABORT    Abort() on the stack, or the waiting task was aborted
         *   DELETED  the stack was disposed or set up anew while the task waited
         */
        template<typename Q, typename std::enable_if<std::is_convertible<Q, T>::value, void>::type* = nullptr>
        mP_INLINE
        mT::result Push( Q&& item, uint32_t timeout = mT::timeout::INFINITE )
        {
            mC::task *activeTask_p = mC::microCore::activeTask();
            uint32_t  begin        = mC::microCore::getTicks();
            Core     *scb_p        = this->_ocb_p;

            do
            {

                uint32_t handle = scb_p->enterCriticalSection();
                {

                    if( scb_p->cnt < scb_p->size )
                    {
                        /*
                         * push a new item on the stack
                         */
                        if constexpr ( std::is_trivially_copyable<T>::value )
                        {
                            *scb_p->io_p = item;
                        }
                        else
                        {
                            new ( scb_p->io_p ) T( std::forward<Q>( item ) );
                        }

                        ++scb_p->io_p;
                        ++scb_p->cnt;

                        activeTask_p->result = mT::result::OK;

                        /*
                         * the most urgent task waiting in Pop() retries
                         *
                         * NOTE
                         * out of line, see object::retryTask(), and only called when a
                         * task waits or a selector watches: nobody would be woken
                         * otherwise
                         */
                    #if ( mP_SUPPORT_SELECT != 0 )
                        if( ( scb_p->pendingList.GetHead() != nullptr ) || ( scb_p->watch_p != nullptr ) )
                    #else
                        if( scb_p->pendingList.GetHead() != nullptr )
                    #endif
                        {
                            object<Core>::retryTask( *scb_p );
                        }

                    }
                    else
                    {
                        /*
                         * wait for an empty space in the queue
                         *
                         * NOTE
                         * out of line, see object::priorityTimeout()
                         */
                        object<Core>::priorityTimeout( scb_p->pushList, activeTask_p, timeout, begin, mT::state::PUSH_STACK );
                    }

                }
                scb_p->leaveCriticalSection( handle );

                /*
                 * task scheduling happens here
                 *****************************************************************************
                 */

            }
            while( activeTask_p->result == mT::result::RETRY );

            /*
             * return the result
             */
            return( activeTask_p->result );
        }

        /*
         * as PushFromISR( *item_p ).
         */
        mT::result PushFromISR( const T *item_p )
        {
            return( PushFromISR( *item_p ) );
        }

        /*
         * as Push( item, NONE ): OK, or TIMEOUT when the stack is full.
         */
        template<typename Q, typename std::enable_if<std::is_convertible<Q, T>::value, void>::type* = nullptr>
        mT::result PushFromISR( Q&& item )
        {
            Core *scb_p = this->_ocb_p;
            mT::result       result;

            uint32_t handle = scb_p->enterCriticalSection();
            {

                if( scb_p->cnt < scb_p->size )
                {
                    /*
                     * push a new item on the stack
                     */
                    if constexpr ( std::is_trivially_copyable<T>::value )
                    {
                        *scb_p->io_p = item;
                    }
                    else
                    {
                        new ( scb_p->io_p ) T( std::forward<Q>( item ) );
                    }

                    ++scb_p->io_p;
                    ++scb_p->cnt;

                    result = mT::result::OK;

                    if( mC::microCore::resumeTask( *scb_p, mT::result::RETRY ) )
                    {
                        mC::microCore::invokeScheduler();
                    }

                }
                else
                {
                    /*
                     * waiting not successful
                     */
                    result = mT::result::TIMEOUT;
                }

            }
            scb_p->leaveCriticalSection( handle );

            /*
             * return the result
             */
            return( result );
        }

        /*
         * takes the top item - the one pushed last - into item and resumes the most
         * urgent task waiting in Push(). waits while the stack is empty; returns at
         * once if it holds an item. item is changed only with OK.
         *   OK       item holds the top item
         *   TIMEOUT  nothing came within timeout ticks; with timeout NONE at once if
         *            empty
         *   ABORT    Abort() on the stack, or the waiting task was aborted
         *   DELETED  the stack was disposed or set up anew while the task waited
         */
        mP_INLINE
        mT::result Pop( T& item, uint32_t timeout = mT::timeout::INFINITE )
        {
            mC::task *activeTask_p = mC::microCore::activeTask();
            uint32_t  begin        = mC::microCore::getTicks();
            Core     *scb_p        = this->_ocb_p;

            do
            {

                uint32_t handle = scb_p->enterCriticalSection();
                {

                    if( scb_p->cnt > 0 )
                    {
                        /*
                         * pop an item off the stack
                         */
                        --scb_p->cnt;
                        --scb_p->io_p;

                        if constexpr ( std::is_trivially_copyable<T>::value )
                        {
                            item = *scb_p->io_p;
                        }
                        else
                        {
                            item = std::move( *scb_p->io_p );

                            if constexpr ( !std::is_trivially_destructible<T>::value )
                            {
                                (scb_p->io_p)->~T();
                            }

                        }

                        activeTask_p->result = mT::result::OK;

                        /*
                         * the most urgent task waiting in Push() retries
                         *
                         * NOTE
                         * out of line, see object::retryTask(), and only called when a
                         * task waits: nobody would be woken otherwise
                         */
                        if( scb_p->pushList.GetHead() != nullptr )
                        {
                            object<Core>::retryTask( scb_p->pushList );
                        }

                    }
                    else
                    {
                        /*
                         * wait for a new item in the queue
                         *
                         * NOTE
                         * out of line, see object::priorityTimeout()
                         */
                        object<Core>::priorityTimeout( scb_p->pendingList, activeTask_p, timeout, begin, mT::state::POP_STACK );
                    }

                }
                scb_p->leaveCriticalSection( handle );

                /*
                 * task scheduling happens here
                 *****************************************************************************
                 */

            }
            while( activeTask_p->result == mT::result::RETRY );

            /*
             * return the result
             */
            return( activeTask_p->result );
        }

        /*
         * as Pop( *item_p, timeout ).
         */
        mP_INLINE
        mT::result Pop( T *item_p, uint32_t timeout = mT::timeout::INFINITE )
        {
            return( Pop( *item_p, timeout ) );
        }

        /*
         * as Pop( item, NONE ): OK, or TIMEOUT when the stack is empty.
         */
        mT::result PopFromISR( T& item )
        {
            Core *scb_p = this->_ocb_p;
            mT::result       result;

            uint32_t handle = scb_p->enterCriticalSection();
            {

                if( scb_p->cnt > 0 )
                {
                    /*
                     * pop an item off the stack
                     */
                    --scb_p->cnt;
                    --scb_p->io_p;

                    if constexpr ( std::is_trivially_copyable<T>::value )
                    {
                        item = *scb_p->io_p;
                    }
                    else
                    {
                        item = std::move( *scb_p->io_p );

                        if constexpr ( !std::is_trivially_destructible<T>::value )
                        {
                            (scb_p->io_p)->~T();
                        }

                    }

                    result = mT::result::OK;

                    if( mC::microCore::resumeTask( scb_p->pushList, mT::result::RETRY ) )
                    {
                        mC::microCore::invokeScheduler();
                    }

                }
                else
                {
                    /*
                     * waiting not successful
                     */
                    result = mT::result::TIMEOUT;
                }

            }
            scb_p->leaveCriticalSection( handle );

            /*
             * return the result
             */
            return( result );
        }

        /*
         * as PopFromISR( *item_p ).
         */
        mT::result PopFromISR( T *item_p )
        {
            return( PopFromISR( *item_p ) );
        }

        /*
         * how many items the stack holds at most.
         */
        size_t Size() const
        {
            return( (this->_ocb_p)->size );
        }

        /*
         * how many items it holds now.
         */
        size_t Count() const
        {
            return( (this->_ocb_p)->cnt );
        }

        /*
         * how many more fit in now.
         */
        size_t Available() const
        {
            return( (this->_ocb_p)->size - (this->_ocb_p)->cnt );
        }

        /*
         * true when it holds no item.
         */
        bool IsEmpty() const
        {
            return( (this->_ocb_p)->cnt == 0 );
        }

        /*
         * true when no item fits in.
         */
        bool IsFull() const
        {
            return( (this->_ocb_p)->cnt == (this->_ocb_p)->size );
        }

        /*
         * destroys all items and resumes the tasks waiting in Push(); those waiting in
         * Pop() keep waiting.
         */
        void Purge()
        {
            Core *scb_p = this->_ocb_p;

            uint32_t handle = scb_p->enterCriticalSection();
            {

                if( scb_p->cnt != 0 )
                {
                    /*
                     * destruct all items
                     */
                    destructItems( scb_p );

                    /*
                     * reset stack
                     */
                    scb_p->io_p = scb_p->memory_p;
                    scb_p->cnt  = 0;

                    /*
                     * up to 'size' slots became available, wake at most
                     * that many of the highest-priority waiters (pushList
                     * is priority-sorted via priorityDelay)
                     */
                    if( mC::microCore::resumePartialTasklist( scb_p->pushList, scb_p->size, mT::result::RETRY ) )
                    {
                        mC::microCore::invokeScheduler();
                    }

                }

            }
            scb_p->leaveCriticalSection( handle );

        }

        /*
         * as Purge().
         */
        void PurgeFromISR()
        {
            Purge();
        }

        /*
         * destroys all items and resumes every waiting task, in Push() and Pop(),
         * with ABORT.
         */
        void Abort()
        {
            Core *scb_p = this->_ocb_p;

            uint32_t handle = scb_p->enterCriticalSection();
            {

                if( scb_p->cnt != 0 )
                {
                    /*
                     * destruct all items
                     */
                    destructItems( scb_p );

                    /*
                     * reset stack
                     */
                    scb_p->io_p = scb_p->memory_p;
                    scb_p->cnt  = 0;
                }

                /*
                 * release all pending tasks
                 *
                 * NOTE
                 * the use of the '|' operator is intended
                 * it is used as a substitute for the '||' operator
                 * because all conditions must be evaluated
                 */
                if( mC::microCore::resumeTasklist( *scb_p, mT::result::ABORT ) |
                    mC::microCore::resumeTasklist( scb_p->pushList,    mT::result::ABORT ) )
                {
                    mC::microCore::invokeScheduler();
                }

            }
            scb_p->leaveCriticalSection( handle );

        }

    public:
        /*
         * as Dispose( this ).
         */
        void Dispose() final
        {
            Dispose( this );
        }

    public:
        /*
         * resumes every waiting task, in Push() and Pop(), with DELETED, destroys the
         * items and gives the memory back. set the stack up anew with operator ()
         * before using it again.
         */
        static void Dispose( Self *stack_p )
        {
            Core *scb_p = stack_p->_ocb_p;

            uint32_t handle = scb_p->enterCriticalSection();
            {
                /*
                 * destruct all items if the stack was initialized
                 */
                if( scb_p->size != 0 )
                {
                    destructItems( scb_p );
                }

                /*
                 * release all pending tasks
                 *
                 * NOTE
                 * the use of the '|' operator is intended
                 * it is used as a substitute for the '||' operator
                 * because all conditions must be evaluated
                 */
                if( mC::microCore::resumeTasklist( *scb_p, mT::result::DELETED ) |
                    mC::microCore::resumeTasklist( scb_p->pushList,    mT::result::DELETED ) )
                {
                    mC::microCore::invokeScheduler();
                }

                /*
                 * re-initialize control block
                 */
                scb_p->dispose();
            }
            scb_p->leaveCriticalSection( handle );

        }

        /*
         * as Dispose( &aStack ).
         */
        static void Dispose( Self& aStack )
        {
            Dispose( &aStack );
        }

    protected:
        void initialize( uint32_t size )
        {
            Core *scb_p = this->_ocb_p;

            /*
             * allocate stack memory
             */
            scb_p->memory_p = (T *) scb_p->a( size * sizeof( T ) );

            /*
             * setup initial values
             */
            scb_p->io_p  = scb_p->memory_p;
            scb_p->cnt   = 0;
            scb_p->size  = size;
        }

    private:
        static void destructItems( Core *scb_p )
        {

            if constexpr ( !std::is_trivially_destructible<T>::value )
            {
                /*
                 * destruct all items
                 */
                while( scb_p->io_p > scb_p->memory_p )
                {
                    --scb_p->io_p;
                    (scb_p->io_p)->~T();
                }

            }

        }

};

/*
 * stack of another policy: it takes the memory of its items from A
 *
 * it is a stack<T> and brings only its constructors: code written for the default
 * policy takes it. the policy belongs to the object, not to the handle: every
 * handle of it, also a stack<T>, takes and gives back the memory there.
 */
template<class T, class A>
class stack final: public stack<T, void>
{
    private:
        using Self = stack;
        using Core = mC::stack<T>;

    public:
        /*
         * creates a stack without memory; set it up with operator () before its first
         * use.
         */
        stack( mT::create create = mT::create::NONE ): stack<T, void>( create )
        {
            this->_ocb_p->setPolicy( &A::allocate, &A::deallocate );
        }

        /*
         * creates a stack for size items with their memory from A.
         */
        stack( size_t size, mT::create create = mT::create::NONE ): stack( create )
        {
            this->initialize( size );
        }

        /*
         * a second handle to the same stack.
         */
        stack( const stack& other ): stack<T, void>( other )
        {
        }

        stack( stack&& other ): stack( other )
        {
        }

        /*
         * copy-and-swap idiom for handle assignment
         */
        mP_COPY_SWAP( Self, Core )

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

