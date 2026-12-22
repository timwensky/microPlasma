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
 * microPlasma LEVEL 7: mP::queue
 *
 ******************************************************************************/
#ifndef __mP_queue_HPP__
#define __mP_queue_HPP__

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
 * queue - a bounded FIFO of objects
 *
 * the payload is treated as an OBJECT, not as bytes: constructors, destructors
 * and move semantics all run. mP::queue<std::string> and
 * mP::queue< mP::queue<int> > are ordinary instantiations, not special cases.
 *
 * the capacity is fixed at construction. Send() waits for room, Overwrite()
 * replaces the oldest entry instead of waiting, and the Bulk variants transfer
 * several items under a single lock.
 *
 * NOTE
 * waiters sit in a FIFO list and a push wakes ALL of them - the kernel cannot
 * know which waiter a given item satisfies. those that lose the race
 * re-suspend with their remaining timeout.
 */
template<class T, class A = void>
class queue;

template<class T>
class queue<T, void>: public object<mC::queue<T>>
{
    private:
        using Self = queue;
        using Core = mC::queue<T>;

    public:
        /*
         * creates a queue without memory (Size() 0); it is set up with operator ().
         */
        queue( mT::create create = mT::create::NONE ): object<Core>( create )
        {
        }

        /*
         * creates a queue for size items with their memory. when that fails the queue
         * has none and Size() is 0.
         */
        queue( size_t size, mT::create create = mT::create::NONE ): object<Core>( create )
        {
            /*
             * initialize the queue
             */
            initialize( size );
        }

        ~queue()
        {
            object<Core>::release();
        }

        queue( const queue& other ): object<Core>( other )
        {
        }

        queue( queue&& other ): queue( other )
        {
        }

        /*
         * copy-and-swap idiom for handle assignment
         */
        mP_COPY_SWAP( Self, Core )

        /*
         * sets the queue up anew: Dispose() - waiting tasks get DELETED, the items are
         * destroyed - then memory for size items, as the constructor.
         */
        void operator () ( size_t size )
        {

            LockScheduler()
            {
                /*
                 * delete the queue
                 */
                Dispose();

                /*
                 * initialize the queue
                 */
                initialize( size );
            }
            UnlockScheduler();

        }

        // -------- SEND --------

        /*
         * as SendToBack( item_p, timeout ).
         */
        mT::result Send( const T *item_p, uint32_t timeout = mT::timeout::INFINITE )
        {
            return( SendToBack( item_p, timeout ) );
        }

        /*
         * as SendBulkToBack( items, n, timeout ).
         */
        mT::result SendBulk( const T items[], size_t n, uint32_t timeout = mT::timeout::INFINITE )
        {
            return( SendBulkToBack( items, n, timeout ) );
        }

        /*
         * as SendToBack( item, timeout ).
         */
        template<typename Q, typename std::enable_if<std::is_convertible<Q, T>::value, void>::type* = nullptr>
        mT::result Send( Q&& item, uint32_t timeout = mT::timeout::INFINITE )
        {
            return( SendToBack( std::forward<Q>( item ), timeout ) );
        }

        /*
         * as SendToBackFromISR( item_p ).
         */
        mT::result SendFromISR( const T *item_p )
        {
            return( SendToBackFromISR( item_p ) );
        }

        /*
         * as SendBulkToBackFromISR( items, n ).
         */
        mT::result SendBulkFromISR( const T items[], size_t n )
        {
            return( SendBulkToBackFromISR( items, n ) );
        }

        /*
         * as SendToBackFromISR( item ).
         */
        template<typename Q, typename std::enable_if<std::is_convertible<Q, T>::value, void>::type* = nullptr>
        mT::result SendFromISR( Q&& item )
        {
            return( SendToBackFromISR( std::forward<Q>( item ) ) );
        }

        // -------- SEND TO BACK --------

        /*
         * as SendToBack( *item_p, timeout ).
         */
        mT::result SendToBack( const T *item_p, uint32_t timeout = mT::timeout::INFINITE )
        {
            return( SendToBack( *item_p, timeout ) );
        }

        /*
         * appends the n items in one step, all or none, items[0] first: waits until
         * all of them fit. n 0 returns OK at once.
         *   OK       the items are in the queue
         *   TIMEOUT  no room for all within timeout ticks; with timeout NONE at once
         *   ABORT    Abort() on the queue, or the waiting task was aborted
         *   DELETED  the queue was disposed or set up anew while the task waited
         *   INVALID  n is above Size(): the items can never fit
         */
        mT::result SendBulkToBack( const T items[], size_t n, uint32_t timeout = mT::timeout::INFINITE )
        {
            /*
             * return immediately if n == 0
             */
            if( n == 0 )
            {
                return( mT::result::OK );
            }

            /*
             * normal queue processing
             */
            mC::task *activeTask_p = mC::microCore::activeTask();
            uint32_t  begin        = mC::microCore::getTicks();
            Core     *qcb_p        = this->_ocb_p;

            do
            {

                uint32_t handle = qcb_p->enterCriticalSection();
                {

                    if( qcb_p->size - qcb_p->cnt >= n )
                    {
                        /*
                         * send new items to the back of the queue
                         */
                        qcb_p->cnt += n;

                        for( uint32_t i = 0; i < n; ++i )
                        {
                            pushBack( qcb_p, items[i] );
                        }

                        activeTask_p->result = mT::result::OK;

                        if( mC::microCore::resumeTasklist( *qcb_p, mT::result::RETRY ) )
                        {
                            mC::microCore::invokeScheduler();
                        }

                    }
                    else if( qcb_p->size >= n )
                    {
                        uint32_t total = ( timeout != mT::timeout::INFINITE ) ? mC::microCore::getTicks() - begin : 0;

                        if( timeout > total )
                        {
                            /*
                             * wait for an empty space in the queue
                             */
                            object<Core>::pendingDelay( qcb_p->senderList, activeTask_p, timeout - total, mT::state::SEND_QUEUE );
                        }
                        else
                        {
                            /*
                             * waiting not successful
                             */
                            activeTask_p->result = mT::result::TIMEOUT;
                        }

                    }
                    else
                    {
                        activeTask_p->result = mT::result::INVALID;
                    }

                }
                qcb_p->leaveCriticalSection( handle );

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
         * appends a copy of item - moved in, if it can be - and resumes every task
         * waiting in Receive...(). waits while the queue is full; returns at once if
         * there is room. waiting tasks are served in the order they came.
         *   OK       the item is in the queue
         *   TIMEOUT  no room within timeout ticks; with timeout NONE at once if full
         *   ABORT    Abort() on the queue, or the waiting task was aborted
         *   DELETED  the queue was disposed or set up anew while the task waited
         */
        template<typename Q, typename std::enable_if<std::is_convertible<Q, T>::value, void>::type* = nullptr>
        mT::result SendToBack( Q&& item, uint32_t timeout = mT::timeout::INFINITE )
        {
            mC::task *activeTask_p = mC::microCore::activeTask();
            uint32_t  begin        = mC::microCore::getTicks();
            Core     *qcb_p        = this->_ocb_p;

            do
            {

                uint32_t handle = qcb_p->enterCriticalSection();
                {

                    if( qcb_p->cnt < qcb_p->size )
                    {
                        /*
                         * send a new item to the back of the queue
                         */
                        ++qcb_p->cnt; pushBack( qcb_p, std::forward<Q>( item ) );

                        activeTask_p->result = mT::result::OK;

                        if( mC::microCore::resumeTasklist( *qcb_p, mT::result::RETRY ) )
                        {
                            mC::microCore::invokeScheduler();
                        }

                    }
                    else
                    {
                        uint32_t total = ( timeout != mT::timeout::INFINITE ) ? mC::microCore::getTicks() - begin : 0;

                        if( timeout > total )
                        {
                            /*
                             * wait for an empty space in the queue
                             */
                            object<Core>::pendingDelay( qcb_p->senderList, activeTask_p, timeout - total, mT::state::SEND_QUEUE );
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
                qcb_p->leaveCriticalSection( handle );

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
         * as SendToBackFromISR( *item_p ).
         */
        mT::result SendToBackFromISR( const T *item_p )
        {
            return( SendToBackFromISR( *item_p ) );
        }

        /*
         * as SendBulkToBack( items, n, NONE ): OK, TIMEOUT when not all fit now, or
         * INVALID when n is above Size().
         */
        mT::result SendBulkToBackFromISR( const T items[], size_t n )
        {
            /*
             * return immediately if n == 0
             */
            if( n == 0 )
            {
                return( mT::result::OK );
            }

            /*
             * normal queue processing
             */
            Core *qcb_p = this->_ocb_p;
            mT::result       result;

            uint32_t handle = qcb_p->enterCriticalSection();
            {

                if( qcb_p->size - qcb_p->cnt >= n  )
                {
                    /*
                     * send new items to the back of the queue
                     */
                    qcb_p->cnt += n;

                    for( uint32_t i = 0; i < n; ++i )
                    {
                        pushBack( qcb_p, items[i] );
                    }

                    result = mT::result::OK;

                    if( mC::microCore::resumeTasklist( *qcb_p, mT::result::RETRY ) )
                    {
                        mC::microCore::invokeScheduler();
                    }

                }
                else if( qcb_p->size >= n )
                {
                    /*
                     * waiting not successful
                     */
                    result = mT::result::TIMEOUT;
                }
                else
                {
                    result = mT::result::INVALID;
                }

            }
            qcb_p->leaveCriticalSection( handle );

            /*
             * return the result
             */
            return( result );
        }

        /*
         * as SendToBack( item, NONE ): OK, or TIMEOUT when the queue is full.
         */
        template<typename Q, typename std::enable_if<std::is_convertible<Q, T>::value, void>::type* = nullptr>
        mT::result SendToBackFromISR( Q&& item )
        {
            Core *qcb_p = this->_ocb_p;
            mT::result       result;

            uint32_t handle = qcb_p->enterCriticalSection();
            {

                if( qcb_p->cnt < qcb_p->size )
                {
                    /*
                     * send a new item to the back of the queue
                     */
                    ++qcb_p->cnt; pushBack( qcb_p, std::forward<Q>( item ) );

                    result = mT::result::OK;

                    if( mC::microCore::resumeTasklist( *qcb_p, mT::result::RETRY ) )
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
            qcb_p->leaveCriticalSection( handle );

            /*
             * return the result
             */
            return( result );
        }

        // -------- SEND TO FRONT --------

        /*
         * as SendToFront( *item_p, timeout ).
         */
        mT::result SendToFront( const T *item_p, uint32_t timeout = mT::timeout::INFINITE )
        {
            return( SendToFront( *item_p, timeout ) );
        }

        /*
         * as SendBulkToBack( items, n, timeout ), but the items go in before the
         * oldest one, each in front of the one before: items[n - 1] is received
         * first.
         */
        mT::result SendBulkToFront( const T items[], size_t n, uint32_t timeout = mT::timeout::INFINITE )
        {
            /*
             * return immediately if n == 0
             */
            if( n == 0 )
            {
                return( mT::result::OK );
            }

            /*
             * normal queue processing
             */
            mC::task *activeTask_p = mC::microCore::activeTask();
            uint32_t  begin        = mC::microCore::getTicks();
            Core     *qcb_p        = this->_ocb_p;

            do
            {

                uint32_t handle = qcb_p->enterCriticalSection();
                {

                    if( qcb_p->size - qcb_p->cnt >= n )
                    {
                        /*
                         * send new items to the front of the queue
                         */
                        qcb_p->cnt += n;

                        for( uint32_t i = 0; i < n; ++i )
                        {
                            pushFront( qcb_p, items[i] );
                        }

                        activeTask_p->result = mT::result::OK;

                        if( mC::microCore::resumeTasklist( *qcb_p, mT::result::RETRY ) )
                        {
                            mC::microCore::invokeScheduler();
                        }

                    }
                    else if( qcb_p->size >= n )
                    {
                        uint32_t total = ( timeout != mT::timeout::INFINITE ) ? mC::microCore::getTicks() - begin : 0;

                        if( timeout > total )
                        {
                            /*
                             * wait for an empty space in the queue
                             */
                            object<Core>::pendingDelay( qcb_p->senderList, activeTask_p, timeout - total, mT::state::SEND_QUEUE );
                        }
                        else
                        {
                            /*
                             * waiting not successful
                             */
                            activeTask_p->result = mT::result::TIMEOUT;
                        }

                    }
                    else
                    {
                        activeTask_p->result = mT::result::INVALID;
                    }

                }
                qcb_p->leaveCriticalSection( handle );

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
         * as SendToBack( item, timeout ), but the item goes in before the oldest one
         * and is received next - for an urgent item.
         */
        template<typename Q, typename std::enable_if<std::is_convertible<Q, T>::value, void>::type* = nullptr>
        mT::result SendToFront( Q&& item, uint32_t timeout = mT::timeout::INFINITE )
        {
            mC::task *activeTask_p = mC::microCore::activeTask();
            uint32_t  begin        = mC::microCore::getTicks();
            Core     *qcb_p        = this->_ocb_p;

            do
            {

                uint32_t handle = qcb_p->enterCriticalSection();
                {

                    if( qcb_p->cnt < qcb_p->size )
                    {
                        /*
                         * send a new item to the front of the queue
                         */
                        ++qcb_p->cnt; pushFront( qcb_p, std::forward<Q>( item ) );

                        activeTask_p->result = mT::result::OK;

                        if( mC::microCore::resumeTasklist( *qcb_p, mT::result::RETRY ) )
                        {
                            mC::microCore::invokeScheduler();
                        }

                    }
                    else
                    {
                        uint32_t total = ( timeout != mT::timeout::INFINITE ) ? mC::microCore::getTicks() - begin : 0;

                        if( timeout > total )
                        {
                            /*
                             * wait for an empty space in the queue
                             */
                            object<Core>::pendingDelay( qcb_p->senderList, activeTask_p, timeout - total, mT::state::SEND_QUEUE );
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
                qcb_p->leaveCriticalSection( handle );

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
         * as SendToFrontFromISR( *item_p ).
         */
        mT::result SendToFrontFromISR( const T *item_p )
        {
            return( SendToFrontFromISR( *item_p ) );
        }

        /*
         * as SendBulkToFront( items, n, NONE ): OK, TIMEOUT when not all fit now, or
         * INVALID when n is above Size().
         */
        mT::result SendBulkToFrontFromISR( const T items[], size_t n )
        {
            /*
             * return immediately if n == 0
             */
            if( n == 0 )
            {
                return( mT::result::OK );
            }

            /*
             * normal queue processing
             */
            Core *qcb_p = this->_ocb_p;
            mT::result       result;

            uint32_t handle = qcb_p->enterCriticalSection();
            {

                if( qcb_p->size - qcb_p->cnt >= n  )
                {
                    /*
                     * send new items to the front of the queue
                     */
                    qcb_p->cnt += n;

                    for( uint32_t i = 0; i < n; ++i )
                    {
                        pushFront( qcb_p, items[i] );
                    }

                    result = mT::result::OK;

                    if( mC::microCore::resumeTasklist( *qcb_p, mT::result::RETRY ) )
                    {
                        mC::microCore::invokeScheduler();
                    }

                }
                else if( qcb_p->size >= n )
                {
                    /*
                     * waiting not successful
                     */
                    result = mT::result::TIMEOUT;
                }
                else
                {
                    result = mT::result::INVALID;
                }

            }
            qcb_p->leaveCriticalSection( handle );

            /*
             * return the result
             */
            return( result );
        }

        /*
         * as SendToFront( item, NONE ): OK, or TIMEOUT when the queue is full.
         */
        template<typename Q, typename std::enable_if<std::is_convertible<Q, T>::value, void>::type* = nullptr>
        mT::result SendToFrontFromISR( Q&& item )
        {
            Core *qcb_p = this->_ocb_p;
            mT::result       result;

            uint32_t handle = qcb_p->enterCriticalSection();
            {

                if( qcb_p->cnt < qcb_p->size )
                {
                    /*
                     * send a new item to the front of the queue
                     */
                    ++qcb_p->cnt; pushFront( qcb_p, std::forward<Q>( item ) );

                    result = mT::result::OK;

                    if( mC::microCore::resumeTasklist( *qcb_p, mT::result::RETRY ) )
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
            qcb_p->leaveCriticalSection( handle );

            /*
             * return the result
             */
            return( result );
        }

        // -------- OVERWRITE --------

        /*
         * as OverwriteToBack( item_p ).
         */
        mT::result Overwrite( const T *item_p )
        {
            return( OverwriteToBack( item_p ) );
        }

        /*
         * as OverwriteBulkToBack( items, n ).
         */
        mT::result OverwriteBulk( const T items[], size_t n )
        {
            return( OverwriteBulkToBack( items, n ) );
        }

        /*
         * as OverwriteToBack( item ).
         */
        template<typename Q, typename std::enable_if<std::is_convertible<Q, T>::value, void>::type* = nullptr>
        mT::result Overwrite( Q&& item )
        {
            return( OverwriteToBack( std::forward<Q>( item ) ) );
        }

        /*
         * as OverwriteToBackFromISR( item_p ).
         */
        mT::result OverwriteFromISR( const T *item_p )
        {
            return( OverwriteToBackFromISR( item_p ) );
        }

        /*
         * as OverwriteBulkToBackFromISR( items, n ).
         */
        mT::result OverwriteBulkFromISR( const T items[], size_t n )
        {
            return( OverwriteBulkToBackFromISR( items, n ) );
        }

        /*
         * as OverwriteToBackFromISR( item ).
         */
        template<typename Q, typename std::enable_if<std::is_convertible<Q, T>::value, void>::type* = nullptr>
        mT::result OverwriteFromISR( Q&& item )
        {
            return( OverwriteToBackFromISR( std::forward<Q>( item ) ) );
        }

        // -------- OVERWRITE TO BACK --------

        /*
         * as OverwriteToBack( *item_p ).
         */
        mT::result OverwriteToBack( const T *item_p )
        {
            return( OverwriteToBack( *item_p ) );
        }

        /*
         * as OverwriteToBack() for each item, items[0] first, in one step. never
         * waits.
         *   OK       the items are in the queue
         *   INVALID  n is above Size(); nothing is changed
         * n 0 returns OK at once.
         */
        mT::result OverwriteBulkToBack( const T items[], size_t n )
        {
            /*
             * return immediately if n == 0
             */
            if( n == 0 )
            {
                return( mT::result::OK );
            }

            /*
             * normal queue processing
             */
            mC::task *activeTask_p = mC::microCore::activeTask();
            Core     *qcb_p        = this->_ocb_p;

            uint32_t handle = qcb_p->enterCriticalSection();
            {

                if( qcb_p->size >= n )
                {
                    /*
                     * send new items to the back of the queue
                     */
                    for( uint32_t i = 0; i < n; ++i, ++qcb_p->cnt )
                    {
                        overwriteBack( qcb_p, items[i] );
                    }

                    if( qcb_p->cnt  >= qcb_p->size )
                    {
                        qcb_p->cnt   = qcb_p->size;
                        qcb_p->out_p = qcb_p->in_p;
                    }

                    activeTask_p->result = mT::result::OK;

                    if( mC::microCore::resumeTasklist( *qcb_p, mT::result::RETRY ) )
                    {
                        mC::microCore::invokeScheduler();
                    }

                }
                else
                {
                    activeTask_p->result = mT::result::INVALID;
                }

            }
            qcb_p->leaveCriticalSection( handle );

            /*
             * return the result
             */
            return( activeTask_p->result );
        }

        /*
         * appends a copy of item, as SendToBack(), but never waits: in a full queue
         * the item replaces the oldest one, which is lost. resumes every task waiting
         * in Receive...(). returns OK. the queue must have memory.
         */
        template<typename Q, typename std::enable_if<std::is_convertible<Q, T>::value, void>::type* = nullptr>
        mT::result OverwriteToBack( Q&& item )
        {
            mC::task *activeTask_p = mC::microCore::activeTask();
            Core     *qcb_p        = this->_ocb_p;

            uint32_t handle = qcb_p->enterCriticalSection();
            {
                overwriteBack( qcb_p, std::forward<Q>( item ) );

                if( qcb_p->cnt < qcb_p->size )
                {
                    ++qcb_p->cnt;
                }
                else
                {
                    qcb_p->out_p = qcb_p->in_p;
                }

                activeTask_p->result = mT::result::OK;

                if( mC::microCore::resumeTasklist( *qcb_p, mT::result::RETRY ) )
                {
                    mC::microCore::invokeScheduler();
                }

            }
            qcb_p->leaveCriticalSection( handle );

            /*
             * return the result
             */
            return( activeTask_p->result );
        }

        /*
         * as OverwriteToBackFromISR( *item_p ).
         */
        mT::result OverwriteToBackFromISR( const T *item_p )
        {
            return( OverwriteToBackFromISR( *item_p ) );
        }

        /*
         * as OverwriteBulkToBack( items, n ).
         */
        mT::result OverwriteBulkToBackFromISR( const T items[], size_t n )
        {
            /*
             * return immediately if n == 0
             */
            if( n == 0 )
            {
                return( mT::result::OK );
            }

            /*
             * normal queue processing
             */
            Core *qcb_p = this->_ocb_p;
            mT::result       result;

            uint32_t handle = qcb_p->enterCriticalSection();
            {

                if( qcb_p->size >= n )
                {
                    /*
                     * send new items to the back of the queue
                     */
                    for( uint32_t i = 0; i < n; ++i, ++qcb_p->cnt )
                    {
                        overwriteBack( qcb_p, items[i] );
                    }

                    if( qcb_p->cnt  >= qcb_p->size )
                    {
                        qcb_p->cnt   = qcb_p->size;
                        qcb_p->out_p = qcb_p->in_p;
                    }

                    result = mT::result::OK;

                    if( mC::microCore::resumeTasklist( *qcb_p, mT::result::RETRY ) )
                    {
                        mC::microCore::invokeScheduler();
                    }

                }
                else
                {
                    result = mT::result::INVALID;
                }

            }
            qcb_p->leaveCriticalSection( handle );

            /*
             * return the result
             */
            return( result );
        }

        /*
         * as OverwriteToBack( item ).
         */
        template<typename Q, typename std::enable_if<std::is_convertible<Q, T>::value, void>::type* = nullptr>
        mT::result OverwriteToBackFromISR( Q&& item )
        {
            Core *qcb_p = this->_ocb_p;

            uint32_t handle = qcb_p->enterCriticalSection();
            {
                overwriteBack( qcb_p, std::forward<Q>( item ) );

                if( qcb_p->cnt < qcb_p->size )
                {
                    ++qcb_p->cnt;
                }
                else
                {
                    qcb_p->out_p = qcb_p->in_p;
                }

                if( mC::microCore::resumeTasklist( *qcb_p, mT::result::RETRY ) )
                {
                    mC::microCore::invokeScheduler();
                }

            }
            qcb_p->leaveCriticalSection( handle );

            /*
             * return the result
             */
            return( mT::result::OK );
        }

        // -------- OVERWRITE TO FRONT --------

        /*
         * as OverwriteToFront( *item_p ).
         */
        mT::result OverwriteToFront( const T *item_p )
        {
            return( OverwriteToFront( *item_p ) );
        }

        /*
         * as OverwriteToFront() for each item, items[0] first, in one step:
         * items[n - 1] is received first. never waits; OK, or INVALID when n is
         * above Size().
         */
        mT::result OverwriteBulkToFront( const T items[], size_t n )
        {
            /*
             * return immediately if n == 0
             */
            if( n == 0 )
            {
                return( mT::result::OK );
            }

            /*
             * normal queue processing
             */
            mC::task *activeTask_p = mC::microCore::activeTask();
            Core     *qcb_p        = this->_ocb_p;

            uint32_t handle = qcb_p->enterCriticalSection();
            {

                if( qcb_p->size >= n )
                {
                    /*
                     * send new items to the front of the queue
                     */
                    for( uint32_t i = 0; i < n; ++i, ++qcb_p->cnt )
                    {
                        overwriteFront( qcb_p, items[i] );
                    }

                    if( qcb_p->cnt >= qcb_p->size )
                    {
                        qcb_p->cnt  = qcb_p->size;
                        qcb_p->in_p = qcb_p->out_p;
                    }

                    activeTask_p->result = mT::result::OK;

                    if( mC::microCore::resumeTasklist( *qcb_p, mT::result::RETRY ) )
                    {
                        mC::microCore::invokeScheduler();
                    }

                }
                else
                {
                    activeTask_p->result = mT::result::INVALID;
                }

            }
            qcb_p->leaveCriticalSection( handle );

            /*
             * return the result
             */
            return( activeTask_p->result );
        }

        /*
         * puts a copy of item in before the oldest one, as SendToFront(), but never
         * waits: in a full queue it replaces the newest item, which is lost. resumes
         * every task waiting in Receive...(). returns OK. the queue must have memory.
         */
        template<typename Q, typename std::enable_if<std::is_convertible<Q, T>::value, void>::type* = nullptr>
        mT::result OverwriteToFront( Q&& item )
        {
            mC::task *activeTask_p = mC::microCore::activeTask();
            Core     *qcb_p        = this->_ocb_p;

            uint32_t handle = qcb_p->enterCriticalSection();
            {
                overwriteFront( qcb_p, std::forward<Q>( item ) );

                if( qcb_p->cnt < qcb_p->size )
                {
                    ++qcb_p->cnt;
                }
                else
                {
                    qcb_p->in_p = qcb_p->out_p;
                }

                activeTask_p->result = mT::result::OK;

                if( mC::microCore::resumeTasklist( *qcb_p, mT::result::RETRY ) )
                {
                    mC::microCore::invokeScheduler();
                }

            }
            qcb_p->leaveCriticalSection( handle );

            /*
             * return the result
             */
            return( activeTask_p->result );
        }

        /*
         * as OverwriteToFrontFromISR( *item_p ).
         */
        mT::result OverwriteToFrontFromISR( const T *item_p )
        {
            return( OverwriteToFrontFromISR( *item_p ) );
        }

        /*
         * as OverwriteBulkToFront( items, n ).
         */
        mT::result OverwriteBulkToFrontFromISR( const T items[], size_t n )
        {
            /*
             * return immediately if n == 0
             */
            if( n == 0 )
            {
                return( mT::result::OK );
            }

            /*
             * normal queue processing
             */
            Core *qcb_p = this->_ocb_p;
            mT::result       result;

            uint32_t handle = qcb_p->enterCriticalSection();
            {

                if( qcb_p->size >= n )
                {
                    /*
                     * send new items to the front of the queue
                     */
                    for( uint32_t i = 0; i < n; ++i, ++qcb_p->cnt )
                    {
                        overwriteFront( qcb_p, items[i] );
                    }

                    if( qcb_p->cnt >= qcb_p->size )
                    {
                        qcb_p->cnt  = qcb_p->size;
                        qcb_p->in_p = qcb_p->out_p;
                    }

                    result = mT::result::OK;

                    if( mC::microCore::resumeTasklist( *qcb_p, mT::result::RETRY ) )
                    {
                        mC::microCore::invokeScheduler();
                    }

                }
                else
                {
                    result = mT::result::INVALID;
                }

            }
            qcb_p->leaveCriticalSection( handle );

            /*
             * return the result
             */
            return( result );
        }

        /*
         * as OverwriteToFront( item ).
         */
        template<typename Q, typename std::enable_if<std::is_convertible<Q, T>::value, void>::type* = nullptr>
        mT::result OverwriteToFrontFromISR( Q&& item )
        {
            Core *qcb_p = this->_ocb_p;

            uint32_t handle = qcb_p->enterCriticalSection();
            {
                overwriteFront( qcb_p, std::forward<Q>( item ) );

                if( qcb_p->cnt < qcb_p->size )
                {
                    ++qcb_p->cnt;
                }
                else
                {
                    qcb_p->in_p = qcb_p->out_p;
                }

                if( mC::microCore::resumeTasklist( *qcb_p, mT::result::RETRY ) )
                {
                    mC::microCore::invokeScheduler();
                }

            }
            qcb_p->leaveCriticalSection( handle );

            /*
             * return the result
             */
            return( mT::result::OK );
        }

        // -------- RECEIVE --------

        /*
         * as Receive( *item_p, timeout ).
         */
        mT::result Receive( T *item_p, uint32_t timeout = mT::timeout::INFINITE )
        {
            return( Receive( *item_p, timeout ) );
        }

        /*
         * takes the n oldest items in one step, oldest into items[0]: waits until n
         * are there. when the timeout runs out it takes what is there, maybe nothing.
         * n above Size() is cut to Size().
         *   OK       received is n
         *   TIMEOUT  received tells how many were taken, 0 to n - 1; with timeout NONE
         *            at once if fewer than n are there
         *   ABORT    as Receive(); received is not set
         *   DELETED  as Receive(); received is not set
         * n 0 returns OK at once, with received 0.
         */
        mT::result ReceiveBulk( T items[], size_t n, size_t& received, uint32_t timeout = mT::timeout::INFINITE )
        {
            /*
             * return immediately if n == 0
             */
            if( n == 0 )
            {
                received = 0;
                return( mT::result::OK );
            }

            mC::task *activeTask_p = mC::microCore::activeTask();
            uint32_t  begin        = mC::microCore::getTicks();
            Core     *qcb_p        = this->_ocb_p;
            bool      isTimeout    = false;

            do
            {

                uint32_t handle = qcb_p->enterCriticalSection();
                {

                    if( isTimeout )
                    {

                        if( isTimeout = ( n > qcb_p->cnt ); isTimeout )
                        {
                            n = qcb_p->cnt;
                        }

                    }

                    if( qcb_p->cnt >= n )
                    {
                        /*
                         * receive items from the queue
                         */
                        qcb_p->cnt -= n;

                        for( uint32_t i = 0; i < n; ++i )
                        {
                            pop( qcb_p, items[i] );
                        }

                        received             = n;
                        activeTask_p->result = ( !isTimeout ) ? mT::result::OK : mT::result::TIMEOUT;

                        if( mC::microCore::resumeTasklist( qcb_p->senderList, mT::result::RETRY ) )
                        {
                            mC::microCore::invokeScheduler();
                        }

                    }
                    else if( qcb_p->size >= n )
                    {
                        uint32_t total = ( timeout != mT::timeout::INFINITE ) ? mC::microCore::getTicks() - begin : 0;

                        if( timeout > total )
                        {
                            /*
                             * wait for a new item in the queue
                             */
                            object<Core>::pendingDelay( qcb_p->pendingList, activeTask_p, timeout - total, mT::state::RECEIVE_QUEUE );
                        }
                        else
                        {
                            /*
                             * waiting not successful, read all available items
                             */
                            isTimeout            = true;
                            activeTask_p->result = mT::result::RETRY;
                        }

                    }
                    else
                    {
                        n                    = qcb_p->size;
                        activeTask_p->result = mT::result::RETRY;
                    }

                }
                qcb_p->leaveCriticalSection( handle );

                /*
                 * task scheduling happens here
                 *****************************************************************************
                 */

                /*
                 * NOTE
                 * a wait that runs out comes back with TIMEOUT from the tick, not
                 * through the branch above that reads what is there. one more
                 * round does that - isTimeout is still false only here
                 */
                if( ( activeTask_p->result == mT::result::TIMEOUT ) && ( !isTimeout ) )
                {
                    isTimeout            = true;
                    activeTask_p->result = mT::result::RETRY;
                }

            }
            while( activeTask_p->result == mT::result::RETRY );

            /*
             * return the result
             */
            return( activeTask_p->result );
        }

        /*
         * takes the oldest item into item and resumes every task waiting in
         * Send...(). waits while the queue is empty; returns at once if it holds an
         * item. item is changed only with OK.
         *   OK       item holds the oldest item
         *   TIMEOUT  nothing came within timeout ticks; with timeout NONE at once if
         *            empty
         *   ABORT    Abort() on the queue, or the waiting task was aborted
         *   DELETED  the queue was disposed or set up anew while the task waited
         */
        mT::result Receive( T& item, uint32_t timeout = mT::timeout::INFINITE )
        {
            mC::task *activeTask_p = mC::microCore::activeTask();
            uint32_t  begin        = mC::microCore::getTicks();
            Core     *qcb_p        = this->_ocb_p;

            do
            {

                uint32_t handle = qcb_p->enterCriticalSection();
                {

                    if( qcb_p->cnt > 0 )
                    {
                        /*
                         * receive an item from the queue
                         */
                        --qcb_p->cnt; pop( qcb_p, item );

                        activeTask_p->result = mT::result::OK;

                        if( mC::microCore::resumeTasklist( qcb_p->senderList, mT::result::RETRY ) )
                        {
                            mC::microCore::invokeScheduler();
                        }

                    }
                    else
                    {
                        uint32_t total = ( timeout != mT::timeout::INFINITE ) ? mC::microCore::getTicks() - begin : 0;

                        if( timeout > total )
                        {
                            /*
                             * wait for a new item in the queue
                             */
                            object<Core>::pendingDelay( qcb_p->pendingList, activeTask_p, timeout - total, mT::state::RECEIVE_QUEUE );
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
                qcb_p->leaveCriticalSection( handle );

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
         * as Receive( item, NONE ): OK, or TIMEOUT when the queue is empty.
         */
        mT::result ReceiveFromISR( T& item )
        {
            Core *qcb_p = this->_ocb_p;
            mT::result       result;

            uint32_t handle = qcb_p->enterCriticalSection();
            {

                if( qcb_p->cnt > 0 )
                {
                    /*
                     * receive an item from the queue
                     */
                    --qcb_p->cnt; pop( qcb_p, item );

                    result = mT::result::OK;

                    if( mC::microCore::resumeTasklist( qcb_p->senderList, mT::result::RETRY ) )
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
            qcb_p->leaveCriticalSection( handle );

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
         * takes up to n of the oldest items, without waiting: OK with received 1 to
         * n, or TIMEOUT when the queue is empty (received is not set). unlike
         * ReceiveBulk(), fewer than n is OK here.
         */
        mT::result ReceiveBulkFromISR( T items[], size_t n, size_t& received )
        {
            /*
             * return immediately if n == 0
             */
            if( n == 0 )
            {
                received = 0;
                return( mT::result::OK );
            }

            Core *qcb_p = this->_ocb_p;
            mT::result       result;

            uint32_t handle = qcb_p->enterCriticalSection();
            {

                if( ( qcb_p->cnt != 0 ) && ( n > qcb_p->cnt ) )
                {
                    n = qcb_p->cnt;
                }

                if( qcb_p->cnt >= n )
                {
                    /*
                     * receive items from the queue
                     */
                    qcb_p->cnt -= n;

                    for( uint32_t i = 0; i < n; ++i )
                    {
                        pop( qcb_p, items[i] );
                    }

                    received = n;
                    result   = mT::result::OK;

                    if( mC::microCore::resumeTasklist( qcb_p->senderList, mT::result::RETRY ) )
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
            qcb_p->leaveCriticalSection( handle );

            /*
             * return the result
             */
            return( result );
        }

        /*
         * how many items the queue holds at most.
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
         * destroys all items and resumes every task waiting in Send...(); those
         * waiting in Receive...() keep waiting.
         */
        void Purge()
        {
            Core *qcb_p = this->_ocb_p;

            uint32_t handle = qcb_p->enterCriticalSection();
            {

                if( qcb_p->cnt != 0 )
                {
                    /*
                     * destruct all items
                     */
                    destructItems( qcb_p );

                    /*
                     * reset queue
                     */
                    qcb_p->out_p = qcb_p->membgn_p;
                    qcb_p->in_p  = qcb_p->membgn_p;
                    qcb_p->cnt   = 0;

                    if( mC::microCore::resumeTasklist( qcb_p->senderList, mT::result::RETRY ) )
                    {
                        mC::microCore::invokeScheduler();
                    }

                }

            }
            qcb_p->leaveCriticalSection( handle );

        }

        /*
         * as Purge().
         */
        void PurgeFromISR()
        {
            Purge();
        }

        /*
         * destroys all items and resumes every waiting task, in Send...() and
         * Receive...(), with ABORT.
         */
        void Abort()
        {
            Core *qcb_p = this->_ocb_p;

            uint32_t handle = qcb_p->enterCriticalSection();
            {

                if( qcb_p->cnt != 0 )
                {
                    /*
                     * destruct all items
                     */
                    destructItems( qcb_p );

                    /*
                     * reset queue
                     */
                    qcb_p->out_p = qcb_p->membgn_p;
                    qcb_p->in_p  = qcb_p->membgn_p;
                    qcb_p->cnt   = 0;
                }

                /*
                 * release all pending tasks
                 *
                 * NOTE
                 * the use of the '|' operator is intended
                 * it is used as a substitute for the '||' operator
                 * because all conditions must be evaluated
                 */
                if( mC::microCore::resumeTasklist( *qcb_p, mT::result::ABORT ) |
                    mC::microCore::resumeTasklist( qcb_p->senderList,  mT::result::ABORT ) )
                {
                    mC::microCore::invokeScheduler();
                }

            }
            qcb_p->leaveCriticalSection( handle );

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
         * resumes every waiting task, in Send...() and Receive...(), with DELETED,
         * destroys the items and gives the memory back (Size() 0). the handles stay
         * valid; set the queue up anew with operator () before using it again.
         */
        static void Dispose( Self *queue_p )
        {
            Core *qcb_p = queue_p->_ocb_p;

            uint32_t handle = qcb_p->enterCriticalSection();
            {
                /*
                 * destruct all items if the queue was initialized
                 */
                if( qcb_p->size != 0 )
                {
                    destructItems( qcb_p );
                }

                /*
                 * release all pending tasks
                 *
                 * NOTE
                 * the use of the '|' operator is intended
                 * it is used as a substitute for the '||' operator
                 * because all conditions must be evaluated
                 */
                if( mC::microCore::resumeTasklist( *qcb_p, mT::result::DELETED ) |
                    mC::microCore::resumeTasklist( qcb_p->senderList,  mT::result::DELETED ) )
                {
                    mC::microCore::invokeScheduler();
                }

                /*
                 * re-initialize control block
                 */
                qcb_p->dispose();
            }
            qcb_p->leaveCriticalSection( handle );

        }

        /*
         * as Dispose( &aQueue ).
         */
        static void Dispose( Self& aQueue )
        {
            Dispose( &aQueue );
        }

    protected:
        void initialize( uint32_t size )
        {
            Core *qcb_p = this->_ocb_p;

            /*
             * allocate queue memory
             */
            if( qcb_p->membgn_p = (T *) qcb_p->a( size * sizeof( T ) ); qcb_p->membgn_p != nullptr )
            {
                /*
                 * setup initial values
                 */
                qcb_p->memend_p = &qcb_p->membgn_p[size - 1];
                qcb_p->out_p    = qcb_p->membgn_p;
                qcb_p->in_p     = qcb_p->membgn_p;
                qcb_p->cnt      = 0;
                qcb_p->size     = size;
            }

        }

        inline void pop( Core *qcb_p, T& item )
        {

            if constexpr ( std::is_trivially_copyable<T>::value )
            {
                item = *qcb_p->out_p;
            }
            else
            {
                item = std::move( *qcb_p->out_p );

                if constexpr ( !std::is_trivially_destructible<T>::value )
                {
                    (qcb_p->out_p)->~T();
                }

            }

            if( qcb_p->out_p < qcb_p->memend_p )
            {
                ++qcb_p->out_p;
            }
            else
            {
                qcb_p->out_p = qcb_p->membgn_p;
            }

        }

        inline void pushBack( Core *qcb_p, const T& item )
        {

            if constexpr ( std::is_trivially_copyable<T>::value )
            {
                *qcb_p->in_p = item;
            }
            else
            {
                new ( qcb_p->in_p ) T( item );
            }

            if( qcb_p->in_p < qcb_p->memend_p )
            {
                ++qcb_p->in_p;
            }
            else
            {
                qcb_p->in_p = qcb_p->membgn_p;
            }

        }

        inline void pushBack( Core *qcb_p, T&& item )
        {

            if constexpr ( std::is_trivially_copyable<T>::value )
            {
                *qcb_p->in_p = item;
            }
            else
            {
                new ( qcb_p->in_p ) T( std::move( item ) );
            }

            if( qcb_p->in_p < qcb_p->memend_p )
            {
                ++qcb_p->in_p;
            }
            else
            {
                qcb_p->in_p = qcb_p->membgn_p;
            }

        }

        inline void pushFront( Core *qcb_p, const T& item )
        {

            if( qcb_p->out_p > qcb_p->membgn_p )
            {
                --qcb_p->out_p;
            }
            else
            {
                qcb_p->out_p = qcb_p->memend_p;
            }

            if constexpr ( std::is_trivially_copyable<T>::value )
            {
                *qcb_p->out_p = item;
            }
            else
            {
                new ( qcb_p->out_p ) T( item );
            }

        }

        inline void pushFront( Core *qcb_p, T&& item )
        {

            if( qcb_p->out_p > qcb_p->membgn_p )
            {
                --qcb_p->out_p;
            }
            else
            {
                qcb_p->out_p = qcb_p->memend_p;
            }

            if constexpr ( std::is_trivially_copyable<T>::value )
            {
                *qcb_p->out_p = item;
            }
            else
            {
                new ( qcb_p->out_p ) T( std::move( item ) );
            }

        }

        inline void overwriteBack( Core *qcb_p, const T& item )
        {

            if constexpr ( std::is_trivially_copyable<T>::value )
            {
                *qcb_p->in_p = item;
            }
            else
            {

                if( qcb_p->cnt >= qcb_p->size )
                {
                    *qcb_p->in_p = item;
                }
                else
                {
                    new ( qcb_p->in_p ) T( item );
                }

            }

            if( qcb_p->in_p < qcb_p->memend_p )
            {
                ++qcb_p->in_p;
            }
            else
            {
                qcb_p->in_p = qcb_p->membgn_p;
            }

        }

        inline void overwriteBack( Core *qcb_p, T&& item )
        {

            if constexpr ( std::is_trivially_copyable<T>::value )
            {
                *qcb_p->in_p = item;
            }
            else
            {

                if( qcb_p->cnt >= qcb_p->size )
                {
                    *qcb_p->in_p = std::move( item );
                }
                else
                {
                    new ( qcb_p->in_p ) T( std::move( item ) );
                }

            }

            if( qcb_p->in_p < qcb_p->memend_p )
            {
                ++qcb_p->in_p;
            }
            else
            {
                qcb_p->in_p = qcb_p->membgn_p;
            }

        }

        inline void overwriteFront( Core *qcb_p, const T& item )
        {

            if( qcb_p->out_p > qcb_p->membgn_p )
            {
                --qcb_p->out_p;
            }
            else
            {
                qcb_p->out_p = qcb_p->memend_p;
            }

            if constexpr ( std::is_trivially_copyable<T>::value )
            {
                *qcb_p->out_p = item;
            }
            else
            {

                if( qcb_p->cnt >= qcb_p->size )
                {
                    *qcb_p->out_p = item;
                }
                else
                {
                    new ( qcb_p->out_p ) T( item );
                }

            }

        }

        inline void overwriteFront( Core *qcb_p, T&& item )
        {

            if( qcb_p->out_p > qcb_p->membgn_p )
            {
                --qcb_p->out_p;
            }
            else
            {
                qcb_p->out_p = qcb_p->memend_p;
            }

            if constexpr ( std::is_trivially_copyable<T>::value )
            {
                *qcb_p->out_p = item;
            }
            else
            {

                if( qcb_p->cnt >= qcb_p->size )
                {
                    *qcb_p->out_p = std::move( item );
                }
                else
                {
                    new ( qcb_p->out_p ) T( std::move( item ) );
                }

            }

        }

    private:
        static void destructItems( Core *qcb_p )
        {

            if constexpr ( !std::is_trivially_destructible<T>::value )
            {
                T *destruct_p = qcb_p->out_p;

                /*
                 * destruct all items
                 */
                for( uint32_t i = qcb_p->cnt; i != 0; --i )
                {
                    destruct_p->~T();

                    if( destruct_p < qcb_p->memend_p )
                    {
                        ++destruct_p;
                    }
                    else
                    {
                        destruct_p = qcb_p->membgn_p;
                    }

                }

            }

        }

};

/*
 * queue of another policy: it takes the memory of its items from A
 *
 * it is a queue<T> and brings only its constructors: code written for the default
 * policy takes it. the policy belongs to the object, not to the handle: every
 * handle of it, also a queue<T>, takes and gives back the memory there.
 */
template<class T, class A>
class queue final: public queue<T, void>
{
    private:
        using Self = queue;
        using Core = mC::queue<T>;

    public:
        /*
         * creates a queue without memory (Size() 0); it is set up with operator ().
         */
        queue( mT::create create = mT::create::NONE ): queue<T, void>( create )
        {
            this->_ocb_p->setPolicy( &A::allocate, &A::deallocate );
        }

        /*
         * creates a queue for size items with their memory from A.
         */
        queue( size_t size, mT::create create = mT::create::NONE ): queue( create )
        {
            this->initialize( size );
        }

        /*
         * a second handle to the same queue.
         */
        queue( const queue& other ): queue<T, void>( other )
        {
        }

        queue( queue&& other ): queue( other )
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

