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
 * microPlasma LEVEL 7: mP::dynqueue
 *
 ******************************************************************************/
#ifndef __mP_dynqueue_HPP__
#define __mP_dynqueue_HPP__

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
 * dynqueue - an unbounded FIFO of objects
 *
 * the same interface as mP::queue, but the entries form a linked list
 * allocated on demand instead of a ring of fixed capacity. Send() therefore
 * waits only once MAX_SIZE items are in the queue. the heap has to hold every
 * item in flight: like everywhere in microPlasma, running out of it is not
 * reported.
 *
 * use dynqueue when the number of items in flight is not known in advance, and
 * mP::queue when it is - a ring costs no allocation per item.
 */
template<class T, size_t CHUNK_SIZE = 16, size_t MAX_SIZE = SIZE_MAX, class A = void>
class dynqueue;

template<class T, size_t CHUNK_SIZE, size_t MAX_SIZE>
class dynqueue<T, CHUNK_SIZE, MAX_SIZE, void>: public object<mC::dynqueue<T, CHUNK_SIZE>>
{
    public:
        typedef T value_type;

    private:
        using Self    = dynqueue;
        using Core    = mC::dynqueue<T, CHUNK_SIZE>;
        using entry_t = typename Core::entry_t;

    public:
        /*
         * creates an empty queue with its first chunk of CHUNK_SIZE entries; further
         * chunks are allocated as items arrive, and go back as they leave.
         */
        dynqueue( mT::create create = mT::create::NONE ): object<Core>( create )
        {
            initialize();
        }

    protected:
        /*
         * as above, with the chunks taken from a and given back to d: the constructor
         * of a dynqueue of another policy hands over the functions of A.
         */
        dynqueue( mT::create create, mC::allocator<>::allocator_t a, mC::allocator<>::deallocator_t d ): object<Core>( create )
        {
            this->_ocb_p->setPolicy( a, d );
            initialize();
        }

    public:

        ~dynqueue()
        {
            object<Core>::release();
        }

        dynqueue( const dynqueue& other ): object<Core>( other )
        {
        }

        dynqueue( dynqueue&& other ): dynqueue( other )
        {
        }

        /*
         * copy-and-swap idiom for handle assignment
         */
        mP_COPY_SWAP( Self, Core )

        /*
         * sets the queue up anew: Dispose() - waiting tasks get DELETED, the items are
         * destroyed - then empty, with a fresh first chunk.
         */
        void operator () ()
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
                initialize();
            }
            UnlockScheduler();

        }

        /*
         * as Send( *item_p, timeout ).
         */
        mT::result Send( const T *item_p, uint32_t timeout = mT::timeout::INFINITE )
        {
            return( Send( *item_p, timeout ) );
        }

        /*
         * appends a copy of item - moved in, if it can be - and resumes every task
         * waiting in Receive...(). waits only while the queue holds MAX_SIZE items;
         * waiting tasks are served in the order they came.
         *   OK       the item is in the queue
         *   TIMEOUT  no room within timeout ticks; with timeout NONE at once if full
         *   ABORT    Abort() on the queue, or the waiting task was aborted
         *   DELETED  the queue was disposed or set up anew while the task waited
         */
        template<typename Q, typename std::enable_if<std::is_convertible<Q, T>::value, void>::type* = nullptr>
        mT::result Send( Q&& item, uint32_t timeout = mT::timeout::INFINITE )
        {
            mC::task *activeTask_p = mC::microCore::activeTask();
            uint32_t  begin        = mC::microCore::getTicks();
            Core     *qcb_p        = this->_ocb_p;

            do
            {

                uint32_t handle = qcb_p->enterCriticalSection();
                {

                    if( qcb_p->cnt < MAX_SIZE )
                    {
                        /*
                         * send a new item to the queue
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
         * appends the n items in one step, all or none: waits until all of them fit.
         * n 0 returns OK at once; n above MAX_SIZE can never fit and returns TIMEOUT
         * at once. results as Send().
         */
        mT::result SendBulk( const T items[], size_t n, uint32_t timeout = mT::timeout::INFINITE )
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
            bool      reachable    = true;

            /*
             * NOTE
             * more than MAX_SIZE items never fit, and waiting for room would last
             * for ever. with the default MAX_SIZE (SIZE_MAX) every n fits: the
             * comparison is left out on purpose there, the compiler would warn that
             * it is always true and break a build with warnings as errors
             */
            if constexpr ( MAX_SIZE != SIZE_MAX )
            {
                reachable = ( n <= MAX_SIZE );
            }

            do
            {

                uint32_t handle = qcb_p->enterCriticalSection();
                {

                    if( MAX_SIZE - qcb_p->cnt >= n )
                    {
                        /*
                         * send new items to the queue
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
                    else
                    {
                        uint32_t total = ( timeout != mT::timeout::INFINITE ) ? mC::microCore::getTicks() - begin : 0;

                        if( ( timeout > total ) && reachable )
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
            Core     *qcb_p = this->_ocb_p;

            do
            {

                uint32_t handle = qcb_p->enterCriticalSection();
                {

                    if( qcb_p->cnt > 0 )
                    {
                        /*
                         * receive an item from the queue
                         */
                        --qcb_p->cnt; popFront( qcb_p, item );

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
         * as Receive( *item_p, timeout ).
         */
        mT::result Receive( T *item_p, uint32_t timeout = mT::timeout::INFINITE )
        {
            return( Receive( *item_p, timeout ) );
        }

        /*
         * takes the n oldest items in one step: waits until n are there. when the
         * timeout runs out it takes what is there, maybe nothing.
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
                            popFront( qcb_p, items[i] );
                        }

                        received             = n;
                        activeTask_p->result = ( !isTimeout ) ? mT::result::OK : mT::result::TIMEOUT;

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
                             * waiting not successful, read all available items
                             */
                            isTimeout            = true;
                            activeTask_p->result = mT::result::RETRY;
                        }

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
         * how many items the queue holds now.
         */
        size_t Count() const
        {
            return( (this->_ocb_p)->cnt );
        }

        /*
         * true when it holds no item.
         */
        bool IsEmpty() const
        {
            return( (this->_ocb_p)->cnt == 0 );
        }

        /*
         * destroys all items, gives the chunks back, starts with a fresh one and
         * resumes every task waiting in Send...(); those waiting in Receive...()
         * keep waiting.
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
                    initialize();

                    /*
                     * resume pending senders
                     */
                    if( mC::microCore::resumeTasklist( qcb_p->senderList, mT::result::RETRY ) )
                    {
                        mC::microCore::invokeScheduler();
                    }

                }

            }
            qcb_p->leaveCriticalSection( handle );

        }

        /*
         * as Purge(), but resumes every waiting task, in Send...() and
         * Receive...(), with ABORT.
         */
        void Abort()
        {
            Core *qcb_p = this->_ocb_p;

            uint32_t handle = qcb_p->enterCriticalSection();
            {
                /*
                 * destruct all items
                 */
                destructItems( qcb_p );

                /*
                 * reset queue
                 */
                initialize();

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
         * destroys the items and gives every chunk back. set the queue up anew with
         * operator () before using it again.
         */
        static void Dispose( Self *queue_p )
        {
            Core *qcb_p = queue_p->_ocb_p;

            uint32_t handle = qcb_p->enterCriticalSection();
            {
                /*
                 * destruct all items
                 */
                destructItems( qcb_p );

                /*
                 * release all pending tasks
                 */

                /*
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

    private:
        inline void initialize()
        {
            Core *qcb_p = this->_ocb_p;

            entry_t *chunk_p = (entry_t *) qcb_p->a( sizeof( entry_t ) );
            qcb_p->outEnd_p  =
            qcb_p->inEnd_p   = &chunk_p->obj[CHUNK_SIZE - 1];
            qcb_p->out_p     =
            qcb_p->in_p      = &chunk_p->obj[0];
            qcb_p->cnt       = 0;

            qcb_p->chunkList.AddTail( chunk_p );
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

            if( qcb_p->in_p < qcb_p->inEnd_p )
            {
                ++qcb_p->in_p;
            }
            else
            {
                entry_t *chunk_p = (entry_t *) qcb_p->a( sizeof( entry_t ) );
                qcb_p->inEnd_p   = &chunk_p->obj[CHUNK_SIZE - 1];
                qcb_p->in_p      = &chunk_p->obj[0];

                qcb_p->chunkList.AddTail( chunk_p );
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

            if( qcb_p->in_p < qcb_p->inEnd_p )
            {
                ++qcb_p->in_p;
            }
            else
            {
                entry_t *chunk_p = (entry_t *) qcb_p->a( sizeof( entry_t ) );
                qcb_p->inEnd_p   = &chunk_p->obj[CHUNK_SIZE - 1];
                qcb_p->in_p      = &chunk_p->obj[0];

                qcb_p->chunkList.AddTail( chunk_p );
            }

        }

        inline void popFront( Core *qcb_p, T& item )
        {

            if constexpr ( std::is_trivially_copyable<T>::value )
            {
                item = *qcb_p->out_p;
            }
            else
            {
                item = std::move( *qcb_p->out_p );
                (qcb_p->out_p)->~T();
            }

            if( qcb_p->out_p < qcb_p->outEnd_p )
            {
                ++qcb_p->out_p;
            }
            else
            {
                entry_t *delChunk_p = qcb_p->chunkList.RemoveHead();
                entry_t *outChunk_p = qcb_p->chunkList.GetHead();
                qcb_p->outEnd_p     = &outChunk_p->obj[CHUNK_SIZE - 1];
                qcb_p->out_p        = &outChunk_p->obj[0];

                qcb_p->d( delChunk_p );
            }

        }

    private:
        static void destructItems( Core *qcb_p )
        {

            /*
             * destruct all items
             */
            if constexpr ( !std::is_trivially_destructible<T>::value )
            {
                entry_t *outChunk_p = qcb_p->chunkList.GetHead();
                T       *outEnd_p   = qcb_p->outEnd_p;
                T       *out_p      = qcb_p->out_p;

                while( out_p != qcb_p->in_p )
                {
                    out_p->~T();

                    if( out_p < outEnd_p )
                    {
                        ++out_p;
                    }
                    else
                    {
                        outChunk_p = qcb_p->chunkList.GetNext( outChunk_p );
                        outEnd_p   = &outChunk_p->obj[CHUNK_SIZE - 1];
                        out_p      = &outChunk_p->obj[0];
                    }

                }

            }

            /*
             * free all buffers
             */
            for( entry_t *delChunk_p = qcb_p->chunkList.RemoveHead(); delChunk_p != nullptr; delChunk_p = qcb_p->chunkList.RemoveHead() )
            {
                qcb_p->d( delChunk_p );
            }

        }

};

/*
 * dynqueue of another policy: it takes the memory of its chunks from A
 *
 * it is a dynqueue<T, CHUNK_SIZE, MAX_SIZE> and brings only its constructors: code
 * written for the default policy takes it. the policy belongs to the object, not
 * to the handle: every handle of it takes and gives back the memory there.
 */
template<class T, size_t CHUNK_SIZE, size_t MAX_SIZE, class A>
class dynqueue final: public dynqueue<T, CHUNK_SIZE, MAX_SIZE, void>
{
    private:
        using Self = dynqueue;
        using Core = mC::dynqueue<T, CHUNK_SIZE>;

    public:
        /*
         * creates an empty queue with its first chunk from A.
         */
        dynqueue( mT::create create = mT::create::NONE )
            : dynqueue<T, CHUNK_SIZE, MAX_SIZE, void>( create, &A::allocate, &A::deallocate )
        {
        }

        /*
         * a second handle to the same dynqueue.
         */
        dynqueue( const dynqueue& other ): dynqueue<T, CHUNK_SIZE, MAX_SIZE, void>( other )
        {
        }

        dynqueue( dynqueue&& other ): dynqueue( other )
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

