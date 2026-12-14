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
 * microPlasma LEVEL 7: mP::integral
 *
 ******************************************************************************/
#ifndef __mP_integral_HPP__
#define __mP_integral_HPP__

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
/**
 * global types
 *******************************************************************************
 */
namespace mT
{

    enum class integral
    {
        equal,
        greater,
        smaller,
        equal_greater,
        equal_smaller,
        unequal
    };

};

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
 * the assignment, increment, decrement and compound assignment operators do
 * not block and are safe to call from an ISR, although an operator cannot
 * carry the FromISR suffix. all Wait... functions block and must not be
 * called from an ISR.
 *
 * if the object is used from ISRs of more than one priority, call
 * EnableCoreLock() on it.
 */
template<typename T>
class integral final: private mC::embedded<mC::integral<T>>, public object<mC::integral<T>>
{
    public:
        static_assert( std::is_integral<T>::value, "mP::integral<T>: T must be of integral type" );

    protected:
    #if mP_SUPPORT_INTEGRAL_BUFFER <= 1
        T& value;
    #else
        T        *value;
        uint32_t& index;
    #endif

    public:
        /*
         * creates an integral with the value 0. tasks wait in the Wait... functions
         * for the value to reach a condition; every change resumes them to test it.
         * the control block lies in the integral itself, as a value lies where it is
         * declared: nothing comes from the heap, and there is no mT::create.
         */
        integral(): object<mC::integral<T>>( static_cast<mC::embedded<mC::integral<T>>&>( *this ) ),
                    value( (this->_ocb_p)->value )
                #if mP_SUPPORT_INTEGRAL_BUFFER > 1
                   ,index( (this->_ocb_p)->index )
                #endif
        {
        }

        /*
         * creates an integral with the value initial.
         */
        integral( T initial ): integral()
        {
        #if mP_SUPPORT_INTEGRAL_BUFFER <= 1
            value = initial;
        #else
            index    = 0;
            value[0] = initial;
        #endif
        }

        ~integral()
        {
            object<mC::integral<T>>::release( true );
        }

        /*
         * unlike the other objects, a copy is a new integral with the value of other,
         * not a second handle to the same one.
         *
         * NOTE
         * the value is read through operator T(): with mP_SUPPORT_INTEGRAL_BUFFER
         * greater than 1 the member value is the ring, not the current value
         */
        integral( const integral& other ): integral( static_cast<T>( other ) )
        {
        }

        integral( integral&& other ): integral( other )
        {
        }

        /*
         * exchanges the values of first and second by two assignments, which
         * resume the waiting tasks as any assignment does. each keeps its control
         * block: it lies in the object.
         */
        friend void swap( integral& first, integral& second )
        {
            T held = static_cast<T>( first );

            first  = static_cast<T>( second );
            second = held;
        }

        /*
         * waits until the value is 1 or more, as WaitUntil( 1, equal_greater ). the
         * value is not changed.
         */
        mT::result Wait( uint32_t timeout = mT::timeout::INFINITE )
        {
            return( WaitUntil( 1, mT::integral::equal_greater, timeout ) );
        }

        /*
         * waits until the value equals until, as WaitUntil( until, equal ).
         */
        mT::result WaitUntil( T until, uint32_t timeout = mT::timeout::INFINITE )
        {
            return( WaitUntil( until, mT::integral::equal, timeout ) );
        }

        /*
         * waits until the value stands to until as waittype says (equal, greater,
         * smaller, equal_greater, equal_smaller, unequal); returns at once if it does.
         * the value is not changed.
         *
         * a waiting task tests the value it finds when it runs again; a value that
         * was replaced before that is missed. with mP_SUPPORT_INTEGRAL_BUFFER greater
         * than 1 it also tests the values it missed, as far as the ring reaches.
         *   OK       the condition is met
         *   TIMEOUT  not within timeout ticks; with timeout NONE at once if the
         *            condition is not met
         *   ABORT    Abort() on the integral, or the waiting task was aborted
         *   DELETED  the integral was disposed while the task waited
         */
        mT::result WaitUntil( T until, mT::integral waittype, uint32_t timeout = mT::timeout::INFINITE )
        {
            mC::task        *activeTask_p = mC::microCore::activeTask();
            uint32_t         begin        = mC::microCore::getTicks();
            mC::integral<T> *icb_p        = this->_ocb_p;
            bool             success      = false;
        #if mP_SUPPORT_INTEGRAL_BUFFER > 1
            uint32_t         idx          = index;       // not under critial section on purpose
        #endif

            do
            {

                uint32_t handle = icb_p->enterCriticalSection();
                {
                #if mP_SUPPORT_INTEGRAL_BUFFER <= 1

                    switch( waittype )
                    {
                        case mT::integral::equal        : success = ( icb_p->value == until ); break;
                        case mT::integral::greater      : success = ( icb_p->value >  until ); break;
                        case mT::integral::smaller      : success = ( icb_p->value <  until ); break;
                        case mT::integral::equal_greater: success = ( icb_p->value >= until ); break;
                        case mT::integral::equal_smaller: success = ( icb_p->value <= until ); break;
                        case mT::integral::unequal      : success = ( icb_p->value != until ); break;
                    }

                #else

                    bool loop;

                    do
                    {

                        switch( waittype )
                        {
                            case mT::integral::equal        : success = ( icb_p->value[idx] == until ); break;
                            case mT::integral::greater      : success = ( icb_p->value[idx] >  until ); break;
                            case mT::integral::smaller      : success = ( icb_p->value[idx] <  until ); break;
                            case mT::integral::equal_greater: success = ( icb_p->value[idx] >= until ); break;
                            case mT::integral::equal_smaller: success = ( icb_p->value[idx] <= until ); break;
                            case mT::integral::unequal      : success = ( icb_p->value[idx] != until ); break;
                        }

                        if( success )
                        {
                            break;
                        }

                        loop = ( idx != index );
                        idx  = ( idx < mP_SUPPORT_INTEGRAL_BUFFER - 1 ) ? idx + 1 : 0;
                    }
                    while( loop );

                #endif

                    if( success )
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
                            object<mC::integral<T>>::pendingDelay( icb_p->pendingList, activeTask_p, timeout - total, mT::state::WAIT_INTEGRAL );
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
                icb_p->leaveCriticalSection( handle );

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
         * waits until the value is above the value at the call, as
         * WaitUntil( value + 1, equal_greater ).
         */
        mT::result WaitIncrement( uint32_t timeout = mT::timeout::INFINITE )
        {
        #if mP_SUPPORT_INTEGRAL_BUFFER <= 1
            return( WaitUntil( value + 1, mT::integral::equal_greater, timeout ) );
        #else
            return( WaitUntil( value[index] + 1, mT::integral::equal_greater, timeout ) );
        #endif
        }

        /*
         * as WaitUntil( value + 1, waittype ), value taken at the call.
         */
        mT::result WaitIncrement( mT::integral waittype, uint32_t timeout = mT::timeout::INFINITE )
        {
        #if mP_SUPPORT_INTEGRAL_BUFFER <= 1
            return( WaitUntil( value + 1, waittype, timeout ) );
        #else
            return( WaitUntil( value[index] + 1, waittype, timeout ) );
        #endif
        }

        /*
         * waits until the value is below the value at the call, as
         * WaitUntil( value - 1, equal_smaller ).
         */
        mT::result WaitDecrement( uint32_t timeout = mT::timeout::INFINITE )
        {
        #if mP_SUPPORT_INTEGRAL_BUFFER <= 1
            return( WaitUntil( value - 1, mT::integral::equal_smaller, timeout ) );
        #else
            return( WaitUntil( value[index] - 1, mT::integral::equal_smaller, timeout ) );
        #endif
        }

        /*
         * as WaitUntil( value - 1, waittype ), value taken at the call.
         */
        mT::result WaitDecrement( mT::integral waittype, uint32_t timeout = mT::timeout::INFINITE )
        {
        #if mP_SUPPORT_INTEGRAL_BUFFER <= 1
            return( WaitUntil( value - 1, waittype, timeout ) );
        #else
            return( WaitUntil( value[index] - 1, waittype, timeout ) );
        #endif
        }

        /*
         * waits until the value differs from the value at the call, as
         * WaitUntil( value, unequal ).
         */
        mT::result AwaitChange( uint32_t timeout = mT::timeout::INFINITE )
        {
        #if mP_SUPPORT_INTEGRAL_BUFFER <= 1
            return( WaitUntil( value, mT::integral::unequal, timeout ) );
        #else
            return( WaitUntil( value[index], mT::integral::unequal, timeout ) );
        #endif
        }

        /*
         * sets the value; a change resumes the waiting tasks. returns v.
         */
        T operator = ( const T v )
        {
            mC::integral<T> *icb_p = this->_ocb_p;

            uint32_t handle = icb_p->enterCriticalSection();
            {
            #if mP_SUPPORT_INTEGRAL_BUFFER <= 1

                if( value != v )
                {
                    value  = v;

                    /*
                     * resume all pending tasks
                     */
                    if( mC::microCore::resumeTasklist( *icb_p, mT::result::RETRY ) )
                    {
                        mC::microCore::invokeScheduler();
                    }

                }

            #else

                if( value[index] != v )
                {
                    uint32_t idx = ( index < mP_SUPPORT_INTEGRAL_BUFFER - 1 ) ? index + 1 : 0;
                    value[idx]   = v;
                    index        = idx;

                    /*
                     * resume all pending tasks
                     */
                    if( mC::microCore::resumeTasklist( *icb_p, mT::result::RETRY ) )
                    {
                        mC::microCore::invokeScheduler();
                    }

                }

            #endif

            }
            icb_p->leaveCriticalSection( handle );

            /*
             * task scheduling happens here
             *****************************************************************************
             */

            return( v );
        }

        /*
         * as operator = ( T ), with the value of other - read through operator T(),
         * see the copy constructor.
         */
        T operator = ( const integral& other )
        {
            return( operator = ( static_cast<T>( other ) ) );
        }

        /*
         * counts the value up, resumes the waiting tasks and returns the new value.
         */
        T operator++ ()      // prefix ++
        {
            mC::integral<T> *icb_p = this->_ocb_p;
            T                v;

            uint32_t handle = icb_p->enterCriticalSection();
            {
            #if mP_SUPPORT_INTEGRAL_BUFFER <= 1

                v = ++value;

                /*
                 * resume all pending tasks
                 */
                if( mC::microCore::resumeTasklist( *icb_p, mT::result::RETRY ) )
                {
                    mC::microCore::invokeScheduler();
                }

            #else

                v            = value[index] + 1;
                uint32_t idx = ( index < mP_SUPPORT_INTEGRAL_BUFFER - 1 ) ? index + 1 : 0;
                value[idx]   = v;
                index        = idx;

                /*
                 * resume all pending tasks
                 */
                if( mC::microCore::resumeTasklist( *icb_p, mT::result::RETRY ) )
                {
                    mC::microCore::invokeScheduler();
                }

            #endif
            }
            icb_p->leaveCriticalSection( handle );

            /*
             * task scheduling happens here
             *****************************************************************************
             */

            return( v );
        }

        /*
         * as operator++ (), but returns the old value.
         */
        T operator++ ( int ) // postfix ++
        {
            mC::integral<T> *icb_p = this->_ocb_p;
            T                v;

            uint32_t handle = icb_p->enterCriticalSection();
            {
            #if mP_SUPPORT_INTEGRAL_BUFFER <= 1

                v = value++;

                /*
                 * resume all pending tasks
                 */
                if( mC::microCore::resumeTasklist( *icb_p, mT::result::RETRY ) )
                {
                    mC::microCore::invokeScheduler();
                }

            #else

                v            = value[index];
                uint32_t idx = ( index < mP_SUPPORT_INTEGRAL_BUFFER - 1 ) ? index + 1 : 0;
                value[idx]   = v + 1;
                index        = idx;

                /*
                 * resume all pending tasks
                 */
                if( mC::microCore::resumeTasklist( *icb_p, mT::result::RETRY ) )
                {
                    mC::microCore::invokeScheduler();
                }

            #endif
            }
            icb_p->leaveCriticalSection( handle );

            /*
             * task scheduling happens here
             *****************************************************************************
             */

            return( v );
        }

        /*
         * counts the value down, resumes the waiting tasks and returns the new value.
         */
        T operator-- ()      // prefix --
        {
            mC::integral<T> *icb_p = this->_ocb_p;
            T                v;

            uint32_t handle = icb_p->enterCriticalSection();
            {
            #if mP_SUPPORT_INTEGRAL_BUFFER <= 1

                v = --value;

                /*
                 * resume all pending tasks
                 */
                if( mC::microCore::resumeTasklist( *icb_p, mT::result::RETRY ) )
                {
                    mC::microCore::invokeScheduler();
                }

            #else

                v            = value[index] - 1;
                uint32_t idx = ( index < mP_SUPPORT_INTEGRAL_BUFFER - 1 ) ? index + 1 : 0;
                value[idx]   = v;
                index        = idx;

                /*
                 * resume all pending tasks
                 */
                if( mC::microCore::resumeTasklist( *icb_p, mT::result::RETRY ) )
                {
                    mC::microCore::invokeScheduler();
                }

            #endif
            }
            icb_p->leaveCriticalSection( handle );

            /*
             * task scheduling happens here
             *****************************************************************************
             */

            return( v );
        }

        /*
         * as operator-- (), but returns the old value.
         */
        T operator-- ( int ) // postfix --
        {
            mC::integral<T> *icb_p = this->_ocb_p;
            T                v;

            uint32_t handle = icb_p->enterCriticalSection();
            {
            #if mP_SUPPORT_INTEGRAL_BUFFER <= 1

                v = value--;

                /*
                 * resume all pending tasks
                 */
                if( mC::microCore::resumeTasklist( *icb_p, mT::result::RETRY ) )
                {
                    mC::microCore::invokeScheduler();
                }

            #else

                v            = value[index];
                uint32_t idx = ( index < mP_SUPPORT_INTEGRAL_BUFFER - 1 ) ? index + 1 : 0;
                value[idx]   = v - 1;
                index        = idx;

                /*
                 * resume all pending tasks
                 */
                if( mC::microCore::resumeTasklist( *icb_p, mT::result::RETRY ) )
                {
                    mC::microCore::invokeScheduler();
                }

            #endif
            }
            icb_p->leaveCriticalSection( handle );

            /*
             * task scheduling happens here
             *****************************************************************************
             */

            return( v );
        }

        /*
         * adds v, resumes the waiting tasks and returns the new value. the same for
         * -=, *= and /=, with the arithmetic of T - overflow, and division by 0, are
         * the caller's.
         */
        T operator += ( const T v )
        {
            mC::integral<T> *icb_p = this->_ocb_p;
            T                result;

            uint32_t handle = icb_p->enterCriticalSection();
            {
            #if mP_SUPPORT_INTEGRAL_BUFFER <= 1

                result = ( value += v );

                /*
                 * resume all pending tasks
                 */
                if( mC::microCore::resumeTasklist( *icb_p, mT::result::RETRY ) )
                {
                    mC::microCore::invokeScheduler();
                }

            #else

                result       = value[index] + v;
                uint32_t idx = ( index < mP_SUPPORT_INTEGRAL_BUFFER - 1 ) ? index + 1 : 0;
                value[idx]   = result;
                index        = idx;

                /*
                 * resume all pending tasks
                 */
                if( mC::microCore::resumeTasklist( *icb_p, mT::result::RETRY ) )
                {
                    mC::microCore::invokeScheduler();
                }

            #endif
            }
            icb_p->leaveCriticalSection( handle );

            /*
             * task scheduling happens here
             *****************************************************************************
             */

            return( result );
        }

        /*
         * as operator += ( v ), subtracting.
         */
        T operator -= ( const T v )
        {
            mC::integral<T> *icb_p = this->_ocb_p;
            T                result;

            uint32_t handle = icb_p->enterCriticalSection();
            {
            #if mP_SUPPORT_INTEGRAL_BUFFER <= 1

                result = ( value -= v );

                /*
                 * resume all pending tasks
                 */
                if( mC::microCore::resumeTasklist( *icb_p, mT::result::RETRY ) )
                {
                    mC::microCore::invokeScheduler();
                }

            #else

                result       = value[index] - v;
                uint32_t idx = ( index < mP_SUPPORT_INTEGRAL_BUFFER - 1 ) ? index + 1 : 0;
                value[idx]   = result;
                index        = idx;

                /*
                 * resume all pending tasks
                 */
                if( mC::microCore::resumeTasklist( *icb_p, mT::result::RETRY ) )
                {
                    mC::microCore::invokeScheduler();
                }

            #endif
            }
            icb_p->leaveCriticalSection( handle );

            /*
             * task scheduling happens here
             *****************************************************************************
             */

            return( result );
        }

        /*
         * as operator += ( v ), multiplying.
         */
        T operator *= ( const T v )
        {
            mC::integral<T> *icb_p = this->_ocb_p;
            T                result;

            uint32_t handle = icb_p->enterCriticalSection();
            {
            #if mP_SUPPORT_INTEGRAL_BUFFER <= 1

                result = ( value *= v );

                /*
                 * resume all pending tasks
                 */
                if( mC::microCore::resumeTasklist( *icb_p, mT::result::RETRY ) )
                {
                    mC::microCore::invokeScheduler();
                }

            #else

                result       = value[index] * v;
                uint32_t idx = ( index < mP_SUPPORT_INTEGRAL_BUFFER - 1 ) ? index + 1 : 0;
                value[idx]   = result;
                index        = idx;

                /*
                 * resume all pending tasks
                 */
                if( mC::microCore::resumeTasklist( *icb_p, mT::result::RETRY ) )
                {
                    mC::microCore::invokeScheduler();
                }

            #endif
            }
            icb_p->leaveCriticalSection( handle );

            /*
             * task scheduling happens here
             *****************************************************************************
             */

            return( result );
        }

        /*
         * as operator += ( v ), dividing.
         */
        T operator /= ( const T v )
        {
            mC::integral<T> *icb_p = this->_ocb_p;
            T                result;

            uint32_t handle = icb_p->enterCriticalSection();
            {
            #if mP_SUPPORT_INTEGRAL_BUFFER <= 1

                result = ( value /= v );

                /*
                 * resume all pending tasks
                 */
                if( mC::microCore::resumeTasklist( *icb_p, mT::result::RETRY ) )
                {
                    mC::microCore::invokeScheduler();
                }

            #else

                result       = value[index] / v;
                uint32_t idx = ( index < mP_SUPPORT_INTEGRAL_BUFFER - 1 ) ? index + 1 : 0;
                value[idx]   = result;
                index        = idx;

                /*
                 * resume all pending tasks
                 */
                if( mC::microCore::resumeTasklist( *icb_p, mT::result::RETRY ) )
                {
                    mC::microCore::invokeScheduler();
                }

            #endif
            }
            icb_p->leaveCriticalSection( handle );

            /*
             * task scheduling happens here
             *****************************************************************************
             */

            return( result );
        }

        integral& operator * ()
        {
            return( *this );
        }

        /*
         * the value, read without the critical section.
         */
    #if mP_SUPPORT_INTEGRAL_BUFFER <= 1
        operator T() const { return( value ); }
    #else
        operator T() const { return( value[index] ); }
    #endif

        /*
         * resumes every waiting task with ABORT; the value stays.
         */
        void Abort()
        {
            mC::integral<T> *icb_p = this->_ocb_p;

            uint32_t handle = icb_p->enterCriticalSection();
            {
                /*
                 * release all pending tasks
                 */
                if( mC::microCore::resumeTasklist( *icb_p, mT::result::ABORT ) )
                {
                    mC::microCore::invokeScheduler();
                }

            }
            icb_p->leaveCriticalSection( handle );

        }

        /*
         * pure assign function, does not take any other action
         */
        void Assign( T v )
        {
        #if mP_SUPPORT_INTEGRAL_BUFFER <= 1
            value = v;
        #else
            value[index] = v;
        #endif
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
         * resumes every waiting task with DELETED and sets the value to 0. the
         * handles stay valid; the integral can be used again.
         */
        static void Dispose( integral *integral_p )
        {
            mC::integral<T> *icb_p = integral_p->_ocb_p;

            uint32_t handle = icb_p->enterCriticalSection();
            {
                /*
                 * release all pending tasks
                 */
                if( mC::microCore::resumeTasklist( *icb_p, mT::result::DELETED ) )
                {
                    mC::microCore::invokeScheduler();
                }

                /*
                 * re-initialize control block
                 */
                icb_p->dispose();
            }
            icb_p->leaveCriticalSection( handle );

        }

        /*
         * as Dispose( &anIntegral ).
         */
        static void Dispose( integral& anIntegral )
        {
            Dispose( &anIntegral );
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

