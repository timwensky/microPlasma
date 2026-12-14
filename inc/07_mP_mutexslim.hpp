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
 * microPlasma LEVEL 7: mP::mutexslim
 *
 ******************************************************************************/
#ifndef __mP_mutexslim_HPP__
#define __mP_mutexslim_HPP__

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
 * mutexslim - a recursive mutex with a timeout, without priority inheritance
 *
 * the deliberate counterpart to mP::mutex. it SUSPENDS the caller and offers
 * Retain( timeout ), but the owner receives no priority boost.
 *
 * choose mP::mutex when a low priority owner must not delay a high priority
 * waiter - there the scheduler runs the owner on the waiter behalf. choose
 * mutexslim when you need a timeout, or when that substitution is not wanted.
 */
class mutexslim final: public object<mC::mutexslim>
{
    private:
        using Self = mutexslim;
        using Core = mC::mutexslim;

    public:
        /*
         * creates a free mutexslim.
         */
        mutexslim( mT::create create = mT::create::NONE ): object<Core>( create )
        {
        }

        mutexslim( const mutexslim& other ): object<Core>( other )
        {
        }

        mutexslim( mutexslim&& other ): mutexslim( other )
        {
        }

        ~mutexslim()
        {
            object<Core>::release();
        }

        /*
         * copy-and-swap idiom for handle assignment
         */
        mP_COPY_SWAP( Self, Core )

        /*
         * takes the mutex; a task that already owns it only counts up. waiting tasks
         * get it in the order of their priority.
         *   OK       the calling task owns the mutex
         *   TIMEOUT  the mutex did not become free within timeout ticks; with timeout
         *            NONE at once if another task owns it
         *   ABORT    the waiting task was aborted
         *   DELETED  the mutex was disposed while the task waited
         */
        mP_INLINE
        mT::result Retain( uint32_t timeout = mT::timeout::INFINITE )
        {
            mC::task *activeTask_p = activeTask();
            uint32_t  begin        = getTicks();
            Core     *mcb_p        = this->_ocb_p;

            do
            {

                LockSystem()
                {

                    if( mcb_p->mutexslim::owner_p == nullptr )
                    {
                        /*
                         * the active task is owning this mutex
                         */
                        mcb_p->mutexslim::owner_p = activeTask_p;
                        activeTask_p->result      = mT::result::OK;
                    }
                    else if( mcb_p->mutexslim::owner_p == activeTask_p )
                    {
                        /*
                         * the active task is recursively retaining this mutex
                         */
                        ++mcb_p->mutexslim::recursionCnt;
                        activeTask_p->result = mT::result::OK;
                    }
                    else
                    {
                        /*
                         * wait for the mutex to become available
                         *
                         * NOTE
                         * out of line, see object::priorityTimeout()
                         */
                        priorityTimeout( mcb_p->pendingList, activeTask_p, timeout, begin, mT::state::RETAIN_MUTEX );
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

            /*
             * return the result
             */
            return( activeTask_p->result );
        }

        /*
         * gives back one Retain() of the calling task; the mutex is free again when
         * every Retain() is given back, and the most urgent waiting task gets it. a
         * task that does not own the mutex changes nothing.
         */
        mP_INLINE
        void Release()
        {
            mC::task *activeTask_p = activeTask();
            Core     *mcb_p        = this->_ocb_p;

            /*
             * make sure to only allow the owner to enter this function
             */
            if( activeTask_p != mcb_p->mutexslim::owner_p )
            {
                return;
            }

            LockSystem()
            {

                if( mcb_p->mutexslim::recursionCnt != 0 )
                {
                    --mcb_p->mutexslim::recursionCnt;
                }
                else
                {
                    /*
                     * nobody owns this mutex anymore
                     */
                    mcb_p->mutexslim::owner_p = nullptr;

                    /*
                     * release the highest priority pending task to retry to retain the mutex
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
                        retryTask( *mcb_p );
                    }

                }

            }
            UnlockSystem();

        }

        /*
         * true when no task owns the mutex.
         */
        bool IsReleased()
        {
            return( (this->_ocb_p)->mutexslim::owner_p == nullptr );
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
         * resumes every task waiting on the mutex with DELETED and leaves it free,
         * whoever owned it. the handles stay valid; the mutex can be used again.
         */
        static void Dispose( mutexslim *mutexslim_p )
        {
            Core *mcb_p = mutexslim_p->_ocb_p;

            LockSystem()
            {
                /*
                 * release all pending tasks
                 */
                if( resumeTasklist( *mcb_p, mT::result::DELETED ) )
                {
                    invokeScheduler();
                }

                /*
                 * re-initialize control block
                 */
                mcb_p->dispose();
            }
            UnlockSystem();

        }

        /*
         * as Dispose( &aMutexslim ).
         */
        static void Dispose( mutexslim& aMutexslim )
        {
            Dispose( &aMutexslim );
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

