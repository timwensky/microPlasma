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
 * microPlasma LEVEL 7: mP::event
 *
 ******************************************************************************/
#ifndef __mP_event_HPP__
#define __mP_event_HPP__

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
 * event - a binary event
 *
 * Wait() blocks until the event is set. two modes:
 *   manual reset   Set() latches, the event stays set until Reset()
 *   auto reset     Set() does not latch while tasks are waiting
 *
 * NOTE
 * Set() wakes ALL waiters in BOTH modes. autoReset controls the LATCHING, not
 * how many waiters are released. Pulse() releases whoever happens to be
 * waiting right now and never latches.
 */
class event final: public object<mC::event>
{
    private:
        using Self = event;
        using Core = mC::event;

    public:
        /*
         * creates an event, not set, with manual reset.
         */
        event( mT::create create = mT::create::NONE ): object<Core>( create )
        {
        }

        /*
         * creates an event, not set; autoReset true for auto reset, false for manual
         * reset.
         */
        event( bool autoReset, mT::create create = mT::create::NONE ): object<Core>( create )
        {
            _ocb_p->autoReset = autoReset;
        }

        ~event()
        {
            object<Core>::release();
        }

        event( const event& other ): object<Core>( other )
        {
        }

        event( event&& other ): event( other )
        {
        }

        /*
         * copy-and-swap idiom for handle assignment
         */
        mP_COPY_SWAP( Self, Core )

        /*
         * Set() for true, Reset() for false.
         */
        const event& operator = ( bool set )
        {
            ( set ) ? Set() : Reset();
            return( *this );
        }

        /*
         * sets the event up anew: Dispose() - waiting tasks get DELETED - then not
         * set, with the mode given.
         */
        void operator () ( bool autoReset = false )
        {
            Core *ecb_p = this->_ocb_p;

            LockScheduler()
            {
                /*
                 * delete the event
                 */
                Dispose();

                /*
                 * set the auto reset value
                 */
                ecb_p->autoReset = autoReset;
            }
            UnlockScheduler();

        }

        /*
         * sets the event and resumes every waiting task with OK. with manual reset it
         * stays set; with auto reset it stays set only when no task was waiting - the
         * next Wait() then takes it. an event that is set already stays as it is.
         */
        void Set()
        {
            Core *ecb_p = this->_ocb_p;

            uint32_t handle = ecb_p->enterCriticalSection();
            {

                if( !ecb_p->isSet )
                {

                    if( ecb_p->pendingList.IsEmpty() )
                    {
                        ecb_p->isSet = true;
                    }
                    else
                    {

                        if( !ecb_p->autoReset )
                        {
                            ecb_p->isSet = true;
                        }

                        if( resumeTasklist( *ecb_p ) )
                        {
                            invokeScheduler();
                        }

                    }

                }

            }
            ecb_p->leaveCriticalSection( handle );

            /*
             * task scheduling happens here
             *****************************************************************************
             */
        }

        /*
         * clears the event; resumes nobody.
         */
        /*
         * NOTE
         * no critical section on purpose - do NOT add one.
         * this is a single indivisible store, and clearing the latch must
         * never resume anybody: nothing became available.
         * every read-modify-write on isSet (Set, Pulse, Wait) runs under the
         * object lock, and a task cannot preempt the holder of that lock.
         * ResetFromISR() reaches this same body; an ISR registered on the
         * object is masked by enterCriticalSection() anyway, and if it is not,
         * the outcome is exactly what the two calls expressed.
         * mP::flags::Reset() DOES lock - it goes through Modify() and must
         * resume, because mT::await::..._RESET waiters wait for that clearing.
         */
        void Reset()
        {
            _ocb_p->isSet = false;
        }

        /*
         * resumes every task waiting right now with OK; the event is not set. does
         * nothing when the event is set already.
         */
        void Pulse()
        {
            Core *ecb_p = this->_ocb_p;

            uint32_t handle = ecb_p->enterCriticalSection();
            {

                if( !ecb_p->isSet )
                {

                    if( resumeTasklist( *ecb_p ) )
                    {
                        invokeScheduler();
                    }

                }

            }
            ecb_p->leaveCriticalSection( handle );

            /*
             * task scheduling happens here
             *****************************************************************************
             */
        }

        /*
         * waits until the event is set; returns at once if it is. with auto reset the
         * call that returns OK clears it again.
         *   OK       the event was set, or set or pulsed while the task waited
         *   TIMEOUT  the event was not set within timeout ticks; with timeout NONE at
         *            once if it is not set
         *   ABORT    Abort() on the event, or the waiting task was aborted
         *   DELETED  the event was disposed or set up anew while the task waited
         */
        mT::result Wait( uint32_t timeout = mT::timeout::INFINITE )
        {
            mC::task *activeTask_p = activeTask();
            Core     *ecb_p        = this->_ocb_p;

            uint32_t handle = ecb_p->enterCriticalSection();
            {

                if( ecb_p->isSet )
                {

                    if( ecb_p->autoReset )
                    {
                        ecb_p->isSet = false;
                    }

                    activeTask_p->result = mT::result::OK;
                }
                else if( timeout == mT::timeout::NONE )
                {
                    /*
                     * waiting not successful
                     */
                    activeTask_p->result = mT::result::TIMEOUT;
                }
                else
                {
                    /*
                     * wait for the event to be set
                     */
                    pendingDelay( ecb_p->pendingList, activeTask_p, timeout, mT::state::WAIT_EVENT );
                }

            }
            ecb_p->leaveCriticalSection( handle );

            /*
             * task scheduling happens here
             *****************************************************************************
             */

            /*
             * return the result
             */
            return( activeTask_p->result );
        }

        /*
         * as Set().
         */
        void SetFromISR()
        {
            Set();
        }

        /*
         * as Reset().
         */
        void ResetFromISR()
        {
            Reset();
        }

        /*
         * as Pulse().
         */
        void PulseFromISR()
        {
            Pulse();
        }

        /*
         * as Wait( NONE ): OK, or TIMEOUT when the event is not set.
         */
        mT::result WaitFromISR()
        {
            Core *ecb_p = this->_ocb_p;
            mT::result result;

            uint32_t handle = ecb_p->enterCriticalSection();
            {

                if( ecb_p->isSet )
                {

                    if( ecb_p->autoReset )
                    {
                        ecb_p->isSet = false;
                    }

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
            ecb_p->leaveCriticalSection( handle );

            /*
             * return the result
             */
            return( result );
        }

        /*
         * true when the event is set.
         */
        bool IsSet() const
        {
            return( _ocb_p->isSet );
        }

        /*
         * as IsSet().
         */
        operator bool() const
        {
            return( _ocb_p->isSet );
        }

        /*
         * switches between auto reset (true) and manual reset (false); the state of
         * the event stays.
         */
        void Autoreset( bool autoReset )
        {
            _ocb_p->autoReset = autoReset;
        }

        /*
         * clears the event and resumes every waiting task with ABORT.
         */
        void Abort()
        {
            Core *ecb_p = this->_ocb_p;

            uint32_t handle = ecb_p->enterCriticalSection();
            {
                ecb_p->isSet = false;

                if( resumeTasklist( *ecb_p, mT::result::ABORT ) )
                {
                    invokeScheduler();
                }

            }
            ecb_p->leaveCriticalSection( handle );

            /*
             * task scheduling happens here
             *****************************************************************************
             */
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
         * resumes every waiting task with DELETED and leaves the event not set, with
         * manual reset. the handles stay valid; the event can be used again.
         */
        static void Dispose( event *event_p )
        {
            Core *ecb_p = event_p->_ocb_p;

            uint32_t handle = ecb_p->enterCriticalSection();
            {
                /*
                 * release all pending tasks
                 */
                if( resumeTasklist( *ecb_p, mT::result::DELETED ) )
                {
                    invokeScheduler();
                }

                /*
                 * re-initialize control block
                 */
                ecb_p->dispose();
            }
            ecb_p->leaveCriticalSection( handle );

        }

        /*
         * as Dispose( &anEvent ).
         */
        static void Dispose( event& anEvent )
        {
            Dispose( &anEvent );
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

