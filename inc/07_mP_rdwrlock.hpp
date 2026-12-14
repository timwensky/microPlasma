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
 * microPlasma LEVEL 7: mP::rdwrlock
 *
 ******************************************************************************/
#ifndef __mP_rdwrlock_HPP__
#define __mP_rdwrlock_HPP__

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
 * NOTE
 * reader preferring by construction: LockReader() succeeds whenever no writer
 * owns the lock, even if writers are waiting - overlapping readers can starve
 * a writer using mT::timeout::INFINITE. this cannot be changed: the control
 * block counts readers without knowing their identity, so blocking a recursive
 * LockReader() would deadlock the object. writers should use a finite timeout.
 */
class rdwrlock final: public object<mC::rdwrlock>
{
    private:
        using Self = rdwrlock;
        using Core = mC::rdwrlock;

    public:
        /*
         * creates a free reader/writer lock.
         */
        rdwrlock( mT::create create = mT::create::NONE ): object<Core>( create )
        {
        }

        rdwrlock( const rdwrlock& other ): object<Core>( other )
        {
        }

        rdwrlock( rdwrlock&& other ): rdwrlock( other )
        {
        }

        ~rdwrlock()
        {
            object<Core>::release();
        }

        /*
         * copy-and-swap idiom for handle assignment
         */
        mP_COPY_SWAP( Self, Core )

        /*
         * takes the lock for writing, alone: waits while readers hold it or another
         * task writes. the writer itself only counts up. waiting tasks are served in
         * the order of their priority; there is no priority inheritance.
         *   OK       the calling task holds the writer lock
         *   TIMEOUT  not within timeout ticks; with timeout NONE at once if the lock
         *            is held
         *   ABORT    the waiting task was aborted
         *   DELETED  the lock was disposed while the task waited
         */
        mT::result LockWriter( uint32_t timeout = mT::timeout::INFINITE )
        {
            mC::task *activeTask_p = activeTask();
            uint32_t  begin        = getTicks();
            Core     *rwb_p        = this->_ocb_p;
            bool      suspend;

            do
            {

                LockSystem()
                {

                    if( suspend = ( rwb_p->rdwrlock::readerLocks != 0 ); !suspend )
                    {

                        if( suspend = ( rwb_p->rdwrlock::writer_p != nullptr ); !suspend )
                        {
                            /*
                             * the active task is owning this lock
                             */
                            rwb_p->rdwrlock::writer_p = activeTask_p;
                            activeTask_p->result      = mT::result::OK;
                        }
                        else if( suspend = ( rwb_p->rdwrlock::writer_p != activeTask_p ); !suspend )
                        {
                            /*
                             * the active task is recursively retaining this writerlock
                             */
                            ++rwb_p->rdwrlock::writerLocks;
                            activeTask_p->result = mT::result::OK;
                        }

                    }

                    if( suspend )
                    {
                        uint32_t total = ( timeout != mT::timeout::INFINITE ) ? getTicks() - begin : 0;

                        if( timeout > total )
                        {
                            /*
                             * wait for the writer lock to become available
                             */
                            priorityDelay( rwb_p->pendingList, activeTask_p, timeout - total, mT::state::LOCK_WRITER );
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
                UnlockSystem();

                /*
                 * task scheduling happens here
                 *****************************************************************************
                 * the currently running task will only enter the following lines of code
                 * once the masterlock was released by the master task.
                 */

            }
            while( activeTask_p->result == mT::result::RETRY );

            /*
             * return the result
             */
            return( activeTask_p->result );
        }

        /*
         * takes the lock for reading, shared with other readers: waits only while
         * another task writes. the writer itself gets OK at once, without a reader
         * being counted. results as LockWriter().
         */
        mT::result LockReader( uint32_t timeout = mT::timeout::INFINITE )
        {
            mC::task *activeTask_p = activeTask();
            uint32_t  begin        = getTicks();
            Core     *rwb_p        = this->_ocb_p;

            do
            {

                LockSystem()
                {

                    if( rwb_p->rdwrlock::writer_p == nullptr )
                    {
                        /*
                         * the active task successfully retains a readerlock
                         */
                        ++rwb_p->rdwrlock::readerLocks;
                        activeTask_p->result = mT::result::OK;
                    }
                    else if( rwb_p->rdwrlock::writer_p == activeTask_p )
                    {
                        /*
                         * the task already owns a writer lock
                         */
                        activeTask_p->result = mT::result::OK;
                    }
                    else
                    {
                        uint32_t total = ( timeout != mT::timeout::INFINITE ) ? getTicks() - begin : 0;

                        if( timeout > total )
                        {
                            /*
                             * wait for the writer lock to become available
                             */
                            priorityDelay( rwb_p->pendingList, activeTask_p, timeout - total, mT::state::LOCK_READER );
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
                UnlockSystem();

                /*
                 * task scheduling happens here
                 *****************************************************************************
                 * the currently running task will only enter the following lines of code
                 * once the masterlock was released by the master task.
                 */

            }
            while( activeTask_p->result == mT::result::RETRY );

            /*
             * return the result
             */
            return( activeTask_p->result );
        }

        /*
         * gives back one LockWriter() of the calling task; when all are given back
         * the lock is free and every waiting task is resumed. a task that does not
         * write changes nothing.
         */
        void UnlockWriter()
        {
            mC::task *activeTask_p = activeTask();
            Core     *rwb_p        = this->_ocb_p;

            /*
             * make sure to only allow the owner to enter this function
             */
            if( activeTask_p != rwb_p->rdwrlock::writer_p )
            {
                return;
            }

            LockSystem()
            {

                if( rwb_p->rdwrlock::writerLocks != 0 )
                {
                    --rwb_p->rdwrlock::writerLocks;
                }
                else
                {
                    /*
                     * nobody owns this writer lock anymore
                     */
                    rwb_p->rdwrlock::writer_p = nullptr;

                    /*
                     * release all pending tasks to retry to retain either a reader or a writer lock
                     * NOTE:
                     * at this point either pending reader locks or pending writer locks may be in the list
                     * and therefore all tasks must be resumed
                     */
                    if( resumeTasklist( *rwb_p, mT::result::RETRY ) )
                    {
                        invokeScheduler();
                    }

                }

            }
            UnlockSystem();

        }

        /*
         * gives back one reader; the last one resumes the most urgent waiting task.
         * readers are counted, not known: every UnlockReader() must match a
         * LockReader() of the same task.
         */
        void UnlockReader()
        {
            Core *rwb_p = this->_ocb_p;

            LockSystem()
            {
                /*
                 * unlock a reader if readers are present &
                 * the active task does not hold a writer lock
                 */
                if( rwb_p->rdwrlock::readerLocks != 0 )
                {

                    if( --rwb_p->rdwrlock::readerLocks == 0 )
                    {
                        /*
                         * release the highest priority task to retain a writer lock
                         * NOTE:
                         * at this point only pending writer locks may be in the list
                         * and therefore it is suitable to only resume the first pending task
                         */
                        if( resumeTask( *rwb_p, mT::result::RETRY ) )
                        {
                            invokeScheduler();
                        }

                    }

                }

            }
            UnlockSystem();

        }

        /*
         * UnlockReader(), then LockWriter( timeout ); not atomic, see the NOTE.
         * results as LockWriter() - after anything but OK the task holds no lock.
         */
        /*
         * NOTE on UpgradeToWriter / DowngradeToReader
         *
         * These operations are intentionally implemented as unlock-then-lock
         * and are therefore NOT atomic. A small window exists between the
         * unlock and the subsequent lock where another task can acquire the
         * lock in a different mode.
         *
         * Atomic upgrade (reader -> writer) is fundamentally impossible with
         * a reader-writer lock that holds its own reader count:
         * the upgrading task's own reader lock keeps readerLocks > 0, so the
         * writer lock can never be acquired without first releasing the
         * reader lock. Once the reader lock is released, the task has no
         * claim on the lock at all, and other tasks may win the race.
         *
         * Atomic downgrade (writer -> reader) would technically be possible
         * (writer_p = nullptr; ++readerLocks; under one lock), but would
         * starve any pending writers. The current fair implementation
         * releases the writer lock and re-queues as a reader, letting
         * higher-priority waiters proceed first.
         *
         * Callers that need protected state across an upgrade must
         * re-validate their assumptions after the upgrade succeeds, or use
         * an upgradable-reader pattern implemented at the application level.
         */
        mT::result UpgradeToWriter( uint32_t timeout = mT::timeout::INFINITE )
        {
            UnlockReader();
            return( LockWriter( timeout ) );
        }

        /*
         * UnlockWriter(), then LockReader( timeout ); not atomic, see the NOTE.
         * results as LockReader() - after anything but OK the task holds no lock.
         */
        mT::result DowngradeToReader( uint32_t timeout = mT::timeout::INFINITE )
        {
            UnlockWriter();
            return( LockReader( timeout ) );
        }

        /*
         * true while a task holds the writer lock.
         */
        bool IsWriterLocked()
        {
            return( (this->_ocb_p)->rdwrlock::writer_p != nullptr );
        }

        /*
         * true while at least one reader holds the lock.
         */
        bool IsReaderLocked()
        {
            return( (this->_ocb_p)->rdwrlock::readerLocks != 0 );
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
         * resumes every waiting task with DELETED and leaves the lock free, whoever
         * held it. the handles stay valid; the lock can be used again.
         */
        static void Dispose( rdwrlock *rdwrlock_p )
        {
            Core *rwb_p = rdwrlock_p->_ocb_p;

            LockSystem()
            {
                /*
                 * release all pending tasks
                 */
                if( resumeTasklist( *rwb_p, mT::result::DELETED ) )
                {
                    invokeScheduler();
                }

                /*
                 * re-initialize control block
                 */
                rwb_p->dispose();
            }
            UnlockSystem();

        }

        /*
         * as Dispose( &aRdwrlock ).
         */
        static void Dispose( rdwrlock& aRdwrlock )
        {
            Dispose( &aRdwrlock );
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

