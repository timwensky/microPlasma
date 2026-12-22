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
 * microPlasma LEVEL 7: mP::mempool
 *
 ******************************************************************************/
#ifndef __mP_mempool_HPP__
#define __mP_mempool_HPP__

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
 * mempool - a private heap with a wait list
 *
 * malloc() and free() on a region of its own, so an allocation cannot fail
 * because an unrelated part of the system exhausted the main heap. and unlike
 * the main heap, malloc() can WAIT for memory to become available.
 *
 * NOTE
 * blocks are variable sized, which is why free() wakes EVERY waiter: only each
 * waiter itself knows whether the freed block covers its request.
 */
template<class A = void>
class mempool;

template<>
class mempool<void>: public object<mC::mempool>
{
    private:
        using Self = mempool;
        using Core = mC::mempool;

    public:
        static constexpr size_t OVERHEAD = mC::heap::OVERHEAD;
        static constexpr size_t MIN_SIZE = mC::heap::MIN_SIZE;

    public:
        /*
         * creates a pool without memory; it is set up with operator ().
         */
        mempool( mT::create create = mT::create::NONE ): object<Core>( create )
        {
        }

        /*
         * creates a pool of size bytes, as operator () ( size ).
         */
        mempool( size_t size, mT::create create = mT::create::NONE ): object<Core>( create )
        {
            operator () ( size );
        }

        ~mempool()
        {
            object<Core>::release();
        }

        mempool( const mempool& other ): object<Core>( other )
        {
        }

        mempool( mempool&& other ): mempool( other )
        {
        }

        /*
         * copy-and-swap idiom for handle assignment
         */
        mP_COPY_SWAP( Self, Core )

        /*
         * sets the pool up anew: Dispose() - waiting tasks get DELETED, the old memory
         * is given back - then takes size bytes through the allocator A. when that
         * fails the pool has no memory: Size() is 0 and nothing can be allocated.
         */
        void operator () ( size_t size )
        {
            Core *mcb_p = this->_ocb_p;

            LockScheduler()
            {
                /*
                 * delete the mempool
                 */
                Dispose();

                /*
                 * create a new mempool
                 */
                if( mcb_p->mem_p = mcb_p->a( size ); mcb_p->mem_p != nullptr )
                {
                    mcb_p->head_p = mC::heap::heapInitialize( mcb_p->mem_p, size );
                    mcb_p->size   = mC::heap::memAvailable( mcb_p->head_p );
                }

            }
            UnlockScheduler();

        }

        /*
         * allocates size bytes from the pool; waits until a free() makes room when
         * there is none; returns at once if there is.
         *   the block  OK
         *   nullptr    no room within timeout ticks (with timeout NONE: no room now),
         *              the waiting task was aborted, or the pool was disposed or set
         *              up anew while the task waited
         */
        void *malloc( size_t size, uint32_t timeout = mT::timeout::INFINITE )
        {
            mC::task *activeTask_p = mC::microCore::activeTask();
            uint32_t  begin        = mC::microCore::getTicks();
            Core     *mcb_p        = this->_ocb_p;
            void     *mem_p;

            do
            {

                uint32_t handle = mcb_p->enterCriticalSection();
                {

                    if( mem_p = mC::heap::heapAlloc( mcb_p->head_p, size ); mem_p != nullptr )
                    {
                        activeTask_p->result = mT::result::OK;
                    }
                    else
                    {
                        uint32_t total = ( timeout != mT::timeout::INFINITE ) ? mC::microCore::getTicks() - begin : 0;

                        if( timeout > total )
                        {
                            /*
                             * wait for memory to become available
                             */
                            object<Core>::pendingDelay( mcb_p->pendingList, activeTask_p, timeout - total, mT::state::WAIT_MEMPOOL );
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
                mcb_p->leaveCriticalSection( handle );

            }
            while( activeTask_p->result == mT::result::RETRY );

            /*
             * task scheduling happens here
             *****************************************************************************
             */

            /*
             * return the result
             */
            return( mem_p );
        }

        /*
         * as malloc( size, NONE ): the block, or nullptr when there is no room.
         */
        void *mallocFromISR( size_t size )
        {
            Core *mcb_p = this->_ocb_p;
            void *mem_p;

            uint32_t handle = mcb_p->enterCriticalSection();
            {
                mem_p = mC::heap::heapAlloc( mcb_p->head_p, size );
            }
            mcb_p->leaveCriticalSection( handle );

            /*
             * return the memory pointer
             */
            return( mem_p );
        }

        /*
         * gives a block from this pool back and resumes every waiting task to try
         * again.
         */
        void free( void *mem_p )
        {
            Core *mcb_p = this->_ocb_p;

            uint32_t handle = mcb_p->enterCriticalSection();
            {
                mC::heap::heapFree( mem_p, mcb_p->head_p );

                if( mC::microCore::resumeTasklist( *mcb_p, mT::result::RETRY ) )
                {
                    mC::microCore::invokeScheduler();
                }

            }
            mcb_p->leaveCriticalSection( handle );

        }

        /*
         * as free( mem_p ).
         */
        mP_INLINE
        void freeFromISR( void *mem_p )
        {
            this->free( mem_p );
        }

        /*
         * the usable bytes of the pool when it was set up - not what is free now.
         */
        mP_INLINE
        size_t Size()
        {
            return( (this->_ocb_p)->size );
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
         * as mempool_p->Size().
         */
        mP_INLINE
        static size_t Size( Self *mempool_p )
        {
            return( (mempool_p->_ocb_p)->size );
        }

        /*
         * as aMempool.Size().
         */
        mP_INLINE
        static size_t Size( Self& aMempool )
        {
            return( (aMempool._ocb_p)->size );
        }

        /*
         * resumes every waiting task with DELETED and gives the memory of the pool
         * back; blocks still in use are lost with it. the handles stay valid; the
         * pool can be set up again with operator ().
         */
        static void Dispose( Self *mempool_p )
        {
            Core *mcb_p = mempool_p->_ocb_p;

            uint32_t handle = mcb_p->enterCriticalSection();
            {
                /*
                 * release all pending tasks
                 */
                if( mC::microCore::resumeTasklist( *mcb_p, mT::result::DELETED ) )
                {
                    mC::microCore::invokeScheduler();
                }

                /*
                 * re-initialize control block
                 */
                mcb_p->dispose();
            }
            mcb_p->leaveCriticalSection( handle );

        }

        /*
         * as Dispose( &aMempool ).
         */
        static void Dispose( Self& aMempool )
        {
            Dispose( &aMempool );
        }

};

/*
 * mempool of another policy: it takes the memory of its region from A
 *
 * it is a mempool<> and brings only its constructors: code written for the default
 * policy takes it. the policy belongs to the object, not to the handle: every
 * handle of it, also a mempool<>, takes and gives back the memory there.
 */
template<class A>
class mempool final: public mempool<void>
{
    private:
        using Self = mempool;
        using Core = mC::mempool;

    public:
        /*
         * creates a pool without memory; it is set up with operator ().
         */
        mempool( mT::create create = mT::create::NONE ): mempool<void>( create )
        {
            this->_ocb_p->setPolicy( &A::allocate, &A::deallocate );
        }

        /*
         * creates a pool of size bytes from A, as operator () ( size ).
         */
        mempool( size_t size, mT::create create = mT::create::NONE ): mempool( create )
        {
            this->operator () ( size );
        }

        /*
         * a second handle to the same mempool.
         */
        mempool( const mempool& other ): mempool<void>( other )
        {
        }

        mempool( mempool&& other ): mempool( other )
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

