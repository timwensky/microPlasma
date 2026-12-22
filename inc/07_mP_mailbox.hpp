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
 * microPlasma LEVEL 7: mP::mailbox
 *
 ******************************************************************************/
#ifndef __mP_mailbox_HPP__
#define __mP_mailbox_HPP__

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
 * mailbox - a single slot for one object
 *
 * a mailbox holds exactly one item. Send() waits until the slot is free,
 * Overwrite() replaces the content without waiting - use the latter for
 * "latest value wins" traffic such as a sensor reading.
 *
 * a trivially copyable payload lives in the slot itself; anything else is held
 * by pointer, in storage taken from the allocator once, when the mailbox is
 * set up: by the constructor, or - with mailbox( false ) - only by operator ().
 * Send() and Overwrite() never allocate.
 */
template<class T, class A = void>
class mailbox;

template<class T>
class mailbox<T, void>: public object<mC::mailbox<T>>
{
    private:
        using Self = mailbox;
        using Core = mC::mailbox<T>;

    public:
        /*
         * creates an empty mailbox. a payload that is not trivially copyable gets its
         * storage from the allocator A at once; IsReady() tells whether that worked.
         */
        mailbox( mT::create create = mT::create::NONE ): object<Core>( create )
        {
            initialize();
        }

        /*
         * as mailbox( create ) with allocate true. with false a payload that is not
         * trivially copyable gets no storage: set the mailbox up with operator ()
         * before its first use.
         */
        mailbox( bool allocate, mT::create create = mT::create::NONE ): object<Core>( create )
        {

            if( allocate )
            {
                initialize();
            }

        }

        ~mailbox()
        {
            object<Core>::release();
        }

        mailbox( const mailbox& other ): object<Core>( other )
        {
        }

        mailbox( mailbox&& other ): mailbox( other )
        {
        }

        /*
         * copy-and-swap idiom for handle assignment
         */
        mP_COPY_SWAP( Self, Core )

        /*
         * sets the mailbox up anew: Dispose() - waiting tasks get DELETED, the content
         * is destroyed - then empty, with fresh storage.
         */
        void operator () ()
        {

            LockScheduler()
            {
                /*
                 * delete the mailbox
                 */
                Dispose();

                /*
                 * initialize the mailbox
                 */
                initialize();
            }
            UnlockScheduler();

        }

        /*
         * as Send( *item_p, timeout ).
         */
        mP_INLINE
        mT::result Send( const T *item_p, uint32_t timeout = mT::timeout::INFINITE )
        {
            return( Send( *item_p, timeout ) );
        }

        /*
         * puts a copy of item into the slot - moved in, if it can be - and resumes the
         * most urgent task waiting in Receive(). waits while the slot is full; returns
         * at once if it is empty. waiting tasks are served in the order of their
         * priority.
         *   OK       the item is in the slot
         *   TIMEOUT  the slot stayed full for timeout ticks; with timeout NONE at once
         *   ABORT    Abort() on the mailbox, or the waiting task was aborted
         *   DELETED  the mailbox was disposed or set up anew while the task waited
         */
        template<typename Q, typename std::enable_if<std::is_convertible<Q, T>::value, void>::type* = nullptr>
        mP_INLINE
        mT::result Send( Q&& item, uint32_t timeout = mT::timeout::INFINITE )
        {
            mC::task *activeTask_p = mC::microCore::activeTask();
            uint32_t  begin        = mC::microCore::getTicks();
            Core     *mcb_p        = this->_ocb_p;

            do
            {

                uint32_t handle = mcb_p->enterCriticalSection();
                {

                    if( mcb_p->empty )
                    {
                        /*
                         * send item to the mailbox
                         */
                        if constexpr ( std::is_trivially_copyable<T>::value )
                        {
                            /*
                             * in this case content is a value type
                             */
                            mcb_p->content = item;
                        }
                        else
                        {
                            /*
                             * in this case content is a pointer type;
                             * we are in the empty-branch, so the storage
                             * holds no constructed object yet and requires
                             * placement new.
                             */
                            new ( mcb_p->content ) T( std::forward<Q>( item ) );
                        }

                        mcb_p->empty         = false;
                        activeTask_p->result = mT::result::OK;

                        /*
                         * the most urgent task waiting in Receive() retries
                         *
                         * NOTE
                         * out of line, see object::retryTask(), and only called when a
                         * task waits or a selector watches: nobody would be woken
                         * otherwise
                         */
                    #if ( mP_SUPPORT_SELECT != 0 )
                        if( ( mcb_p->pendingList.GetHead() != nullptr ) || ( mcb_p->watch_p != nullptr ) )
                    #else
                        if( mcb_p->pendingList.GetHead() != nullptr )
                    #endif
                        {
                            object<Core>::retryTask( *mcb_p );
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
                        object<Core>::priorityTimeout( mcb_p->senderList, activeTask_p, timeout, begin, mT::state::SEND_MAILBOX );
                    }

                }
                mcb_p->leaveCriticalSection( handle );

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
         * as SendFromISR( *item_p ).
         */
        mT::result SendFromISR( const T *item_p )
        {
            return( SendFromISR( *item_p ) );
        }

        /*
         * as Send( item, NONE ): OK, or TIMEOUT when the slot is full.
         */
        template<typename Q, typename std::enable_if<std::is_convertible<Q, T>::value, void>::type* = nullptr>
        mT::result SendFromISR( Q&& item )
        {
            Core       *mcb_p = this->_ocb_p;
            mT::result  result;

            uint32_t handle = mcb_p->enterCriticalSection();
            {

                if( mcb_p->empty )
                {
                    /*
                     * send item to the mailbox
                     */
                    if constexpr ( std::is_trivially_copyable<T>::value )
                    {
                        /*
                         * in this case content is a value type
                         */
                        mcb_p->content = item;
                    }
                    else
                    {
                        /*
                         * in this case content is a pointer type;
                         * we are in the empty-branch, so the storage
                         * holds no constructed object yet and requires
                         * placement new.
                         */
                        new ( mcb_p->content ) T( std::forward<Q>( item ) );
                    }

                    mcb_p->empty = false;
                    result       = mT::result::OK;

                    if( mC::microCore::resumeTask( *mcb_p, mT::result::RETRY ) )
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
            mcb_p->leaveCriticalSection( handle );

            /*
             * return the result
             */
            return( result );
        }

        /*
         * as Overwrite( *item_p ).
         */
        mT::result Overwrite( const T *item_p )
        {
            return( Overwrite( *item_p ) );
        }

        /*
         * puts item into the slot, full or not - the old content is replaced - and
         * resumes the most urgent task waiting in Receive(). never waits; returns OK.
         */
        template<typename Q, typename std::enable_if<std::is_convertible<Q, T>::value, void>::type* = nullptr>
        mT::result Overwrite( Q&& item )
        {
            mC::task *activeTask_p = mC::microCore::activeTask();
            Core     *mcb_p        = this->_ocb_p;

            do
            {

                uint32_t handle = mcb_p->enterCriticalSection();
                {
                    /*
                     * send item to the mailbox
                     */
                    if constexpr ( std::is_trivially_copyable<T>::value )
                    {
                        /*
                         * in this case content is a value type
                         */
                        mcb_p->content = item;
                    }
                    else
                    {
                        /*
                         * in this case content is a pointer type
                         */
                        if( mcb_p->empty )
                        {
                            new ( mcb_p->content ) T( std::forward<Q>( item ) );
                        }
                        else
                        {
                            *mcb_p->content = std::forward<Q>( item );
                        }

                    }

                    mcb_p->empty         = false;
                    activeTask_p->result = mT::result::OK;

                    if( mC::microCore::resumeTask( *mcb_p, mT::result::RETRY ) )
                    {
                        mC::microCore::invokeScheduler();
                    }

                }
                mcb_p->leaveCriticalSection( handle );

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
         * as OverwriteFromISR( *item_p ).
         */
        mT::result OverwriteFromISR( const T *item_p )
        {
            return( OverwriteFromISR( *item_p ) );
        }

        /*
         * as Overwrite( item ).
         */
        template<typename Q, typename std::enable_if<std::is_convertible<Q, T>::value, void>::type* = nullptr>
        mT::result OverwriteFromISR( Q&& item )
        {
            Core *mcb_p = this->_ocb_p;

            uint32_t handle = mcb_p->enterCriticalSection();
            {
                /*
                 * send item to the mailbox
                 */
                if constexpr ( std::is_trivially_copyable<T>::value )
                {
                    /*
                     * in this case content is a value type
                     */
                    mcb_p->content = item;
                }
                else
                {
                    /*
                     * in this case content is a pointer type
                     */
                    if( mcb_p->empty )
                    {
                        new ( mcb_p->content ) T( std::forward<Q>( item ) );
                    }
                    else
                    {
                        *mcb_p->content = std::forward<Q>( item );
                    }

                }

                mcb_p->empty = false;

                if( mC::microCore::resumeTask( *mcb_p, mT::result::RETRY ) )
                {
                    mC::microCore::invokeScheduler();
                }

            }
            mcb_p->leaveCriticalSection( handle );

            /*
             * return the result
             */
            return( mT::result::OK );
        }

        /*
         * takes the content of the slot into item, empties the slot and resumes the
         * most urgent task waiting in Send(). waits while the slot is empty; returns
         * at once if it is full. item is changed only with OK.
         *   OK       item holds the content
         *   TIMEOUT  the slot stayed empty for timeout ticks; with timeout NONE at
         *            once
         *   ABORT    Abort() on the mailbox, or the waiting task was aborted
         *   DELETED  the mailbox was disposed or set up anew while the task waited
         */
        mP_INLINE
        mT::result Receive( T& item, uint32_t timeout = mT::timeout::INFINITE )
        {
            mC::task *activeTask_p = mC::microCore::activeTask();
            uint32_t  begin        = mC::microCore::getTicks();
            Core     *mcb_p        = this->_ocb_p;

            do
            {

                uint32_t handle = mcb_p->enterCriticalSection();
                {

                    if( !mcb_p->empty )
                    {
                        /*
                         * receive an item from the mailbox
                         */
                        mcb_p->empty = true;

                        if constexpr ( std::is_trivially_copyable<T>::value )
                        {
                            /*
                             * in this case content is a value type
                             */
                            item = mcb_p->content;
                        }
                        else
                        {
                            /*
                             * in this case content is a pointer type
                             */
                            item = std::move( *mcb_p->content );

                            if constexpr ( !std::is_trivially_destructible<T>::value )
                            {
                                (mcb_p->content)->~T();
                            }

                        }

                        activeTask_p->result = mT::result::OK;

                        /*
                         * the most urgent task waiting in Send() retries
                         *
                         * NOTE
                         * out of line, see object::retryTask(), and only called when a
                         * task waits: nobody would be woken otherwise
                         */
                        if( mcb_p->senderList.GetHead() != nullptr )
                        {
                            object<Core>::retryTask( mcb_p->senderList );
                        }

                    }
                    else
                    {
                        /*
                         * wait for a new item in the mailbox
                         *
                         * NOTE
                         * out of line, see object::priorityTimeout()
                         */
                        object<Core>::priorityTimeout( mcb_p->pendingList, activeTask_p, timeout, begin, mT::state::RECEIVE_MAILBOX );
                    }

                }
                mcb_p->leaveCriticalSection( handle );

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
         * as Receive( *item_p, timeout ).
         */
        mP_INLINE
        mT::result Receive( T *item_p, uint32_t timeout = mT::timeout::INFINITE )
        {
            return( Receive( *item_p, timeout ) );
        }

        /*
         * as Receive( item, NONE ): OK, or TIMEOUT when the slot is empty.
         */
        mT::result ReceiveFromISR( T& item )
        {
            Core       *mcb_p = this->_ocb_p;
            mT::result  result;

            uint32_t handle = mcb_p->enterCriticalSection();
            {

                if( !mcb_p->empty )
                {
                    /*
                     * receive item
                     */
                    mcb_p->empty = true;

                    if constexpr ( std::is_trivially_copyable<T>::value )
                    {
                        /*
                         * in this case content is a value type
                         */
                        item = mcb_p->content;
                    }
                    else
                    {
                        /*
                         * in this case content is a pointer type
                         */
                        item = std::move( *mcb_p->content );

                        if constexpr ( !std::is_trivially_destructible<T>::value )
                        {
                            (mcb_p->content)->~T();
                        }

                    }

                    result = mT::result::OK;

                    if( mC::microCore::resumeTask( mcb_p->senderList, mT::result::RETRY ) )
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
            mcb_p->leaveCriticalSection( handle );

            /*
             * return the result
             */
            return( result );
        }

        /*
         * as ReceiveFromISR( *item_p ).
         */
        mT::result ReceiveFromISR( T *item_p )
        {
            return( ReceiveFromISR( *item_p ) );
        }

        /*
         * true when the slot is empty.
         */
        bool IsEmpty() const
        {
            return( (this->_ocb_p)->empty );
        }

        /*
         * true when the slot holds an item.
         */
        bool IsFull() const
        {
            return( !(this->_ocb_p)->empty );
        }

        /*
         * true when the mailbox has storage for its content - always for a trivially
         * copyable payload.
         */
        bool IsReady() const
        {

            if constexpr ( !std::is_trivially_copyable<T>::value )
            {
                return( (this->_ocb_p)->content != nullptr );
            }
            else
            {
                return( true );
            }

        }

        /*
         * destroys the content, if any, empties the slot and resumes the most urgent
         * task waiting in Send().
         */
        void Purge()
        {
            Core *mcb_p = this->_ocb_p;

            uint32_t handle = mcb_p->enterCriticalSection();
            {

                if( !mcb_p->empty )
                {
                    /*
                     * destruct item
                     */
                    if constexpr ( !std::is_trivially_destructible<T>::value )
                    {
                        (mcb_p->content)->~T();
                    }

                    /*
                     * reset mailbox
                     */
                    mcb_p->empty = true;

                    /*
                     * exactly one slot became available, wake the
                     * highest-priority waiter only (senderList is
                     * priority-sorted via priorityDelay)
                     */
                    if( mC::microCore::resumeTask( mcb_p->senderList, mT::result::RETRY ) )
                    {
                        mC::microCore::invokeScheduler();
                    }

                }

            }
            mcb_p->leaveCriticalSection( handle );

        }

        /*
         * as Purge().
         */
        void PurgeFromISR()
        {
            Purge();
        }

        /*
         * destroys the content, if any, empties the slot and resumes every waiting
         * task, in Send() and Receive(), with ABORT.
         */
        void Abort()
        {
            Core *mcb_p = this->_ocb_p;

            uint32_t handle = mcb_p->enterCriticalSection();
            {
                /*
                 * destruct all items
                 */
                if( !mcb_p->empty )
                {

                    if constexpr ( !std::is_trivially_destructible<T>::value )
                    {
                        (mcb_p->content)->~T();
                    }

                    /*
                     * reset mailbox
                     */
                    mcb_p->empty = true;
                }

                /*
                 * release all pending tasks
                 *
                 * NOTE
                 * the use of the '|' operator is intended
                 * it is used as a substitute for the '||' operator
                 * because all conditions must be evaluated
                 */
                if( mC::microCore::resumeTasklist( *mcb_p, mT::result::ABORT ) |
                    mC::microCore::resumeTasklist( mcb_p->senderList,  mT::result::ABORT ) )
                {
                    mC::microCore::invokeScheduler();
                }

            }
            mcb_p->leaveCriticalSection( handle );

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
         * resumes every waiting task, in Send() and Receive(), with DELETED, destroys
         * the content and gives the storage back. a mailbox whose payload is not
         * trivially copyable is set up anew with operator () before it is used again.
         */
        static void Dispose( Self *mailbox_p )
        {
            Core *mcb_p = mailbox_p->_ocb_p;

            uint32_t handle = mcb_p->enterCriticalSection();
            {
                /*
                 * destruct item if present
                 */
                if( !mcb_p->empty )
                {

                    if constexpr ( !std::is_trivially_destructible<T>::value )
                    {
                        (mcb_p->content)->~T();
                    }

                }

                /*
                 * release all pending tasks
                 */
                LockSystem()
                {
                    /*
                     * NOTE
                     * the use of the '|' operator is intended
                     * it is used as a substitute for the '||' operator
                     * because all conditions must be evaluated
                     */
                    if( mC::microCore::resumeTasklist( *mcb_p, mT::result::DELETED ) |
                        mC::microCore::resumeTasklist( mcb_p->senderList,  mT::result::DELETED ) )
                    {
                        mC::microCore::invokeScheduler();
                    }

                }
                UnlockSystem();

                /*
                 * re-initialize control block
                 */
                mcb_p->dispose();
            }
            mcb_p->leaveCriticalSection( handle );

        }

        /*
         * as Dispose( &aMailbox ).
         */
        static void Dispose( Self& aMailbox )
        {
            Dispose( &aMailbox );
        }

    protected:
        void initialize()
        {
            Core *mcb_p = this->_ocb_p;

            /*
             * allocate mailbox memory
             */
            if constexpr ( !std::is_trivially_copyable<T>::value )
            {
                mcb_p->content = (T *) mcb_p->a( sizeof( T ) );
            }

            /*
             * setup initial values
             */
            mcb_p->empty = true;
        }

};

/*
 * mailbox of another policy: it takes the memory of its slot from A
 *
 * it is a mailbox<T> and brings only its constructors: code written for the default
 * policy takes it. the policy belongs to the object, not to the handle: every
 * handle of it, also a mailbox<T>, takes and gives back the memory there.
 */
template<class T, class A>
class mailbox final: public mailbox<T, void>
{
    private:
        using Self = mailbox;
        using Core = mC::mailbox<T>;

    public:
        /*
         * creates an empty mailbox with the storage of its slot from A.
         */
        mailbox( mT::create create = mT::create::NONE ): mailbox( true, create )
        {
        }

        /*
         * as above; with allocate false without the storage, until operator ().
         */
        mailbox( bool allocate, mT::create create = mT::create::NONE ): mailbox<T, void>( false, create )
        {
            this->_ocb_p->setPolicy( &A::allocate, &A::deallocate );

            if( allocate )
            {
                this->initialize();
            }

        }

        /*
         * a second handle to the same mailbox.
         */
        mailbox( const mailbox& other ): mailbox<T, void>( other )
        {
        }

        mailbox( mailbox&& other ): mailbox( other )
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

