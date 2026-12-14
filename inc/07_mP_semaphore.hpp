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
 * microPlasma LEVEL 7: mP::semaphore
 *
 ******************************************************************************/
#ifndef __mP_semaphore_HPP__
#define __mP_semaphore_HPP__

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
 * semaphore - a counting semaphore
 *
 * Wait() consumes one count. Release( n ) adds n and wakes the n most urgent
 * waiters - which is why the wait list is priority sorted.
 *
 * Wait( peek ) tests without consuming. Reset() forces the count to zero and
 * deliberately wakes nobody: nothing became available.
 *
 * NOTE
 * Wait( peek ) is a template that takes only a bool. so a number - 0 too -
 * goes to Wait( timeout ): s.Wait( 100 ) takes one count within 100 ticks,
 * s.Wait( true ) only looks
 */
class semaphore final: public object<mC::semaphore>
{
    private:
        using Self = semaphore;
        using Core = mC::semaphore;

    public:
        /*
         * creates a semaphore with the count 0 and no upper limit (UINT32_MAX).
         */
        semaphore( mT::create create = mT::create::NONE ): semaphore( 0, create )
        {
        }

        /*
         * creates a semaphore with the count initialCnt and no upper limit.
         */
        semaphore( uint32_t initialCnt,  mT::create create = mT::create::NONE  ): semaphore( initialCnt, UINT32_MAX, create )
        {
        }

        /*
         * creates a semaphore with the count initialCnt and the upper limit
         * maximumCnt. initialCnt is taken as given; keep it at or below maximumCnt.
         */
        semaphore( uint32_t initialCnt, uint32_t maximumCnt, mT::create create = mT::create::NONE  ): object<Core>( create )
        {
            /*
             * setup initial values
             */
            _ocb_p->cnt = initialCnt;
            _ocb_p->max = maximumCnt;
        }

        ~semaphore()
        {
            object<Core>::release();
        }

        semaphore( const semaphore& other ): object<Core>( other )
        {
        }

        semaphore( semaphore&& other ): semaphore( other )
        {
        }

        /*
         * copy-and-swap idiom for handle assignment
         */
        mP_COPY_SWAP( Self, Core )

        /*
         * sets the semaphore up anew: Dispose() - waiting tasks get DELETED - then
         * count and upper limit as given.
         */
        void operator () ( uint32_t initialCnt = 0, uint32_t maximumCnt = UINT32_MAX )
        {
            Core *scb_p = this->_ocb_p;

            LockScheduler()
            {
                /*
                 * delete the semaphore
                 */
                Dispose();

                /*
                 * setup initial values
                 */
                scb_p->cnt = initialCnt;
                scb_p->max = maximumCnt;
            }
            UnlockScheduler();

        }

        /*
         * NOTE
         * no critical section on purpose - do NOT add one.
         * this is a single indivisible store, and zeroing the count must never
         * resume anybody: nothing became available.
         * every read-modify-write on cnt (Wait, Release, Set) runs under the
         * object lock, and there is deliberately no ResetFromISR - so only a
         * task can get here, and a task cannot preempt the holder of that lock.
         */
        void Reset()
        {
            _ocb_p->cnt = 0;
        }

        /*
         * takes one count, as Wait( false, timeout ).
         */
        mT::result Wait( uint32_t timeout = mT::timeout::INFINITE )
        {
            return( Wait( false, timeout ) );
        }

        /*
         * waits until the count is above 0 and takes one; with peek it only looks and
         * leaves the count as it is. waiting tasks are served in the order of their
         * priority.
         *   OK       a count was there (and, without peek, is taken)
         *   TIMEOUT  the count stayed 0 for timeout ticks; with timeout NONE at once
         *   ABORT    Abort() on the semaphore, or the waiting task was aborted
         *   DELETED  the semaphore was disposed or set up anew while the task waited
         */
        mT::result Wait( bool peek, uint32_t timeout )
        {
            mC::task *activeTask_p = activeTask();
            uint32_t  begin        = getTicks();
            Core     *scb_p        = this->_ocb_p;

            do
            {

                uint32_t handle = scb_p->enterCriticalSection();
                {

                    if( scb_p->cnt > 0 )
                    {
                        /*
                         * decrement counter
                         */
                        if( !peek )
                        {
                            --scb_p->cnt;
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
                             * wait for the semaphore to become available
                             */
                            priorityDelay( scb_p->pendingList, activeTask_p, timeout - total, mT::state::WAIT_SEMAPHORE );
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
         * as Wait( peek, mT::timeout::INFINITE ).
         */
        template<typename B, typename std::enable_if<std::is_same<B, bool>::value, void>::type* = nullptr>
        mT::result Wait( B peek )
        {
            return( Wait( peek, mT::timeout::INFINITE ) );
        }

        /*
         * as Wait( peek, NONE ): OK, or TIMEOUT when the count is 0.
         */
        mT::result WaitFromISR( bool peek = false )
        {
            Core       *scb_p = this->_ocb_p;
            mT::result  result;

            uint32_t handle = scb_p->enterCriticalSection();
            {

                if( scb_p->cnt > 0 )
                {
                    /*
                     * decrement counter
                     */
                    if( !peek )
                    {
                        --scb_p->cnt;
                    }

                    /*
                     * waiting succesful
                     */
                    result = mT::result::OK;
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

            return( result );
        }

        /*
         * adds cnt to the count, but not beyond the upper limit, and resumes as many
         * of the most urgent waiting tasks as counts were added.
         */
        void Release( uint32_t cnt = 1 )
        {
            Core *scb_p = this->_ocb_p;

            uint32_t handle = scb_p->enterCriticalSection();
            {

                if( uint32_t available = scb_p->max - scb_p->cnt; cnt > available )
                {
                    cnt = available;
                }

                /*
                 * increment counter
                 */
                scb_p->cnt += cnt;

                /*
                 * resume cnt pending tasks
                 */
                if( resumePartialTasklist( *scb_p, cnt, mT::result::RETRY ) )
                {
                    invokeScheduler();
                }

            }
            scb_p->leaveCriticalSection( handle );

            /*
             * task scheduling happens here
             *****************************************************************************
             */

        }

        /*
         * as Release( cnt ).
         */
        void ReleaseFromISR( uint32_t cnt = 1 )
        {
            Release( cnt );
        }

        /*
         * sets the count to cnt, but not beyond the upper limit, and resumes as many
         * of the most urgent waiting tasks as the new count allows.
         */
        void Set( uint32_t cnt )
        {
            Core *scb_p = this->_ocb_p;

            uint32_t handle = scb_p->enterCriticalSection();
            {

                if( cnt > scb_p->max )
                {
                    cnt = scb_p->max;
                }

                /*
                 * set counter
                 */
                scb_p->cnt = cnt;

                /*
                 * resume cnt pending tasks
                 */
                if( resumePartialTasklist( *scb_p, cnt, mT::result::RETRY ) )
                {
                    invokeScheduler();
                }

            }
            scb_p->leaveCriticalSection( handle );

            /*
             * task scheduling happens here
             *****************************************************************************
             */

        }

        /*
         * as Set( cnt ).
         */
        void SetFromISR( uint32_t cnt )
        {
            Set( cnt );
        }

        /*
         * the count.
         */
        uint32_t GetCount() const
        {
            return( (this->_ocb_p)->cnt );
        }

        /*
         * the upper limit of the count.
         */
        uint32_t GetMaximumCount() const
        {
            return( _ocb_p->max );
        }

        /*
         * sets the count to 0 and resumes every waiting task with ABORT.
         */
        void Abort()
        {
            Core *scb_p = this->_ocb_p;

            uint32_t handle = scb_p->enterCriticalSection();
            {
                scb_p->cnt = 0;

                /*
                 * release all pending tasks
                 */
                if( resumeTasklist( *scb_p, mT::result::ABORT ) )
                {
                    invokeScheduler();
                }

            }
            scb_p->leaveCriticalSection( handle );

        }

    public:
        /*
         * as Dispose( this ).
         */
        void Dispose()
        {
            Dispose( this );
        }

    public:
        /*
         * resumes every waiting task with DELETED, sets the count to 0 and removes the
         * upper limit. the handles stay valid; the semaphore can be used again.
         */
        static void Dispose( semaphore *semaphore_p )
        {
            Core *scb_p = semaphore_p->_ocb_p;

            uint32_t handle = scb_p->enterCriticalSection();
            {
                /*
                 * release all pending tasks
                 */
                if( resumeTasklist( *scb_p, mT::result::DELETED ) )
                {
                    invokeScheduler();
                }

                /*
                 * re-initialize control block
                 */
                scb_p->dispose();
            }
            scb_p->leaveCriticalSection( handle );

        }

        /*
         * as Dispose( &aSemaphore ).
         */
        static void Dispose( semaphore& aSemaphore )
        {
            Dispose( &aSemaphore );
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
};  // namespace mP
};  // namespace microPlasma

#endif

