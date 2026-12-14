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
 * microPlasma LEVEL 7: mP::countdown
 *
 ******************************************************************************/
#ifndef __mP_countdown_HPP__
#define __mP_countdown_HPP__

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
 * operator++ and operator-- do not block and are safe to call from an ISR,
 * although an operator cannot carry the FromISR suffix. Wait() blocks and
 * must not be called from an ISR.
 *
 * if the object is used from ISRs of more than one priority, call
 * EnableCoreLock() on it.
 */
class countdown final: private mC::embedded<mC::countdown>, public object<mC::countdown>
{
    protected:
       uint32_t& value;

    public:
        /*
         * creates a countdown with the value 0. tasks wait in Wait() until the value
         * has come down to 0. the control block lies in the countdown itself, as a
         * value lies where it is declared: nothing comes from the heap, and there is
         * no mT::create.
         */
        countdown(): object<mC::countdown>( static_cast<mC::embedded<mC::countdown>&>( *this ) ),
                     value( (this->_ocb_p)->value )
        {
        }

        /*
         * creates a countdown with the value initial.
         */
        countdown( uint32_t initial ): countdown()
        {
            value = initial;
        }

        ~countdown()
        {
            object<mC::countdown>::release( true );
        }

        /*
         * unlike the other objects, a copy is a new countdown with the value of other,
         * not a second handle to the same one.
         */
        countdown( const countdown& other ): countdown( other.value )
        {
        }

        countdown( countdown&& other ): countdown( other )
        {
        }

        /*
         * exchanges the values of first and second by two assignments; one that
         * brings a value to 0 resumes the waiting tasks, as any assignment does.
         * each keeps its control block: it lies in the object.
         */
        friend void swap( countdown& first, countdown& second )
        {
            uint32_t held = static_cast<uint32_t>( first );

            first  = static_cast<uint32_t>( second );
            second = held;
        }

        /*
         * waits until the value is 0; returns at once if it is.
         *   OK       the value is 0
         *   TIMEOUT  the value did not come down to 0 within timeout ticks; with
         *            timeout NONE at once if it is not 0
         *   ABORT    Abort() on the countdown, or the waiting task was aborted
         *   DELETED  the countdown was disposed while the task waited
         */
        mT::result Wait( uint32_t timeout = mT::timeout::INFINITE )
        {
            mC::task      *activeTask_p = mC::microCore::activeTask();
            uint32_t       begin        = mC::microCore::getTicks();
            mC::countdown *ccb_p        = this->_ocb_p;

            do
            {
                uint32_t handle = ccb_p->enterCriticalSection();
                {
                    if( ccb_p->value == 0 )
                    {
                        /*
                         * waiting successful
                         */
                        activeTask_p->result = mT::result::OK;
                    }
                    else
                    {
                        uint32_t total = ( timeout != mT::timeout::INFINITE ) ? mC::microCore::getTicks() - begin : 0;

                        if( timeout > total )
                        {
                            /*
                             * wait for the counter to reach a new value
                             */
                            object<mC::countdown>::pendingDelay( ccb_p->pendingList, activeTask_p, timeout - total, mT::state::WAIT_COUNTDOWN );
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
                ccb_p->leaveCriticalSection( handle );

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
         * sets the value; reaching 0 resumes every waiting task. returns v.
         */
        uint32_t operator = ( const uint32_t v )
        {
            mC::countdown *ccb_p = this->_ocb_p;

            uint32_t handle = ccb_p->enterCriticalSection();
            {

                if( value != v )
                {
                    value = v;

                    if( value == 0 )
                    {
                        /*
                         * resume all pending tasks
                         */
                        if( mC::microCore::resumeTasklist( *ccb_p, mT::result::RETRY ) )
                        {
                            mC::microCore::invokeScheduler();
                        }

                    }

                }

            }
            ccb_p->leaveCriticalSection( handle );

            /*
             * task scheduling happens here
             *****************************************************************************
             */

            return( v );
        }

        /*
         * as operator = ( uint32_t ), with the value of other.
         */
        uint32_t operator = ( const countdown& other )
        {
            return( operator = ( other.value ) );
        }

        /*
         * counts the value up and returns the new value.
         */
        uint32_t operator++ ()      // prefix ++
        {
            mC::countdown *ccb_p = this->_ocb_p;
            uint32_t       v;

            uint32_t handle = ccb_p->enterCriticalSection();
            {
                v = ++value;
            }
            ccb_p->leaveCriticalSection( handle );

            /*
             * task scheduling happens here
             *****************************************************************************
             */

            return( v );
        }

        /*
         * counts the value up and returns the old value.
         */
        uint32_t operator++ ( int ) // postfix ++
        {
            mC::countdown *ccb_p = this->_ocb_p;
            uint32_t       v;

            uint32_t handle = ccb_p->enterCriticalSection();
            {
                v = value++;
            }
            ccb_p->leaveCriticalSection( handle );

            /*
             * task scheduling happens here
             *****************************************************************************
             */

            return( v );
        }

        /*
         * counts the value down, never below 0, and returns the new value; reaching 0
         * resumes every waiting task.
         */
        uint32_t operator-- ()      // prefix --
        {
            mC::countdown *ccb_p = this->_ocb_p;
            uint32_t       v;

            uint32_t handle = ccb_p->enterCriticalSection();
            {

                if( value != 0 )
                {

                    if( --value == 0 )
                    {
                        /*
                         * resume all pending tasks
                         */
                        if( mC::microCore::resumeTasklist( *ccb_p, mT::result::RETRY ) )
                        {
                            mC::microCore::invokeScheduler();
                        }

                    }

                }

                v = value;
            }
            ccb_p->leaveCriticalSection( handle );

            /*
             * task scheduling happens here
             *****************************************************************************
             */

            return( v );
        }

        /*
         * as operator-- (), but returns the old value.
         */
        uint32_t operator-- ( int ) // postfix --
        {
            mC::countdown *ccb_p = this->_ocb_p;
            uint32_t       v;

            uint32_t handle = ccb_p->enterCriticalSection();
            {
                v = value;

                if( value != 0 )
                {

                    if( --value == 0 )
                    {
                        /*
                         * resume all pending tasks
                         */
                        if( mC::microCore::resumeTasklist( *ccb_p, mT::result::RETRY ) )
                        {
                            mC::microCore::invokeScheduler();
                        }

                    }

                }

            }
            ccb_p->leaveCriticalSection( handle );

            /*
             * task scheduling happens here
             *****************************************************************************
             */

            return( v );
        }

        countdown& operator * ()
        {
            return( *this );
        }

        /*
         * the value, read without the critical section.
         */
        operator uint32_t() const { return( value ); }

        /*
         * resumes every task waiting on the countdown with ABORT; the value stays.
         */
        void Abort()
        {
            mC::countdown *ccb_p = this->_ocb_p;

            uint32_t handle = ccb_p->enterCriticalSection();
            {
                /*
                 * release all pending tasks
                 */
                if( mC::microCore::resumeTasklist( *ccb_p, mT::result::ABORT ) )
                {
                    mC::microCore::invokeScheduler();
                }

            }
            ccb_p->leaveCriticalSection( handle );

        }

        /*
         * pure assign function, does not take any other action
         */
        void Assign( uint32_t v )
        {
            value = v;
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
         * resumes every task waiting on the countdown with DELETED and sets the value
         * to 0. the handles stay valid; the countdown can be used again.
         */
        static void Dispose( countdown *countdown_p )
        {
            mC::countdown *ccb_p = countdown_p->_ocb_p;

            uint32_t handle = ccb_p->enterCriticalSection();
            {
                /*
                 * release all pending tasks
                 */
                if( mC::microCore::resumeTasklist( *ccb_p, mT::result::DELETED ) )
                {
                    mC::microCore::invokeScheduler();
                }

                /*
                 * re-initialize control block
                 */
                ccb_p->dispose();
            }
            ccb_p->leaveCriticalSection( handle );

        }

        /*
         * as Dispose( &aCountdown ).
         */
        static void Dispose( countdown& aCountdown )
        {
            Dispose( &aCountdown );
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

