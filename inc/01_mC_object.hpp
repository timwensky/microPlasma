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
 * microPlasma LEVEL 1: mC::object
 *
 ******************************************************************************/
#ifndef __mC_object_HPP__
#define __mC_object_HPP__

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
 * forward declarations of needed types
 *******************************************************************************
 */
namespace mC
{
    class task;
};

namespace mC
{
/**
 * global types
 *******************************************************************************
 */

/**
 * global constants
 *******************************************************************************
 */
namespace create
{
    
    enum: uint32_t
    {
        timer = 0x80000000,
        mutex = 0x40000000
    };
    
};

/**
 * global macros
 *******************************************************************************
 */
/*
 * helper templates for NVIC backup/disable/restore in object's
 * enterCriticalSection / leaveCriticalSection. these unfold the per-bank
 * operations over mP_NVIC_MAX_IxER banks at compile-time.
 *
 * NOTE
 * guarded because they are only used in the mP_NVIC_MAX_IxER != 0 branch of
 * enter/leaveCriticalSection. with the default 0 the array parameters below
 * would be references to arrays of size 0, which C++ does not allow.
 */
#if ( mP_NVIC_MAX_IxER != 0 )

template<uint32_t N>
struct mP_NVIC_BACKUP
{
    static void execute( const uint32_t (&ICER)[mP_NVIC_MAX_IxER], uint32_t (&ISER)[mP_NVIC_MAX_IxER] )
    {
        if constexpr ( N > 0 )
        {
            mP_NVIC_BACKUP<N - 1>::execute( ICER, ISER );

            ISER[N - 1] = ( NVIC->ISER[N - 1] & ICER[N - 1] );
        }
    }
};

template<uint32_t N>
struct mP_NVIC_DISABLE
{
    static void execute( const uint32_t (&ICER)[mP_NVIC_MAX_IxER] )
    {
        if constexpr ( N > 0 )
        {
            mP_NVIC_DISABLE<N - 1>::execute( ICER );

            NVIC->ICER[N - 1] = ICER[N - 1];
        }
    }
};

template<uint32_t N>
struct mP_NVIC_RESTORE
{
    static void execute( const uint32_t (&ISER)[mP_NVIC_MAX_IxER] )
    {
        if constexpr ( N > 0 )
        {
            mP_NVIC_RESTORE<N - 1>::execute( ISER );

            NVIC->ISER[N - 1] = ISER[N - 1];
        }
    }
};

#endif  // ( mP_NVIC_MAX_IxER != 0 )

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
 * core object class
 */
class object
{
    public:
        uint32_t referenceCnt;

        task    *owner_p;        // the task owning & therefore locking this object
        uint32_t recursionCnt;

        uint32_t create;

        uint32_t lockPriority;
        bool     interrupts;

    #if ( mP_NVIC_MAX_IxER == 0 )
        uint32_t volatile *nvicICER_p;
        uint32_t volatile *nvicISER_p;
        uint32_t ICER;
        uint32_t ISER;
    #else
        /*
         * the NVIC implements at most eight ISER/ICER banks; a larger value
         * indexes past NVIC->ISER[7] into the CMSIS reserved region
         */
        static_assert( mP_NVIC_MAX_IxER <= 8,
                       "mP_NVIC_MAX_IxER: the NVIC has at most 8 ISER/ICER registers" );

        uint32_t ICER[mP_NVIC_MAX_IxER];
        uint32_t ISER[mP_NVIC_MAX_IxER];
    #endif

    public:
        object( uint32_t option ): referenceCnt( 0 ),
                                   owner_p     ( nullptr ),
                                   recursionCnt( 0 ),
                                   create      ( option ),
                                   lockPriority( mC::lock::SHP ),
                                   interrupts  ( false ),
                                   _criticalCnt( 0 )
        {
        #if ( mP_NVIC_MAX_IxER == 0 )
            ICER = 0;
        #else
            mP_INIT_ARRAY<uint32_t, mP_NVIC_MAX_IxER, 0>::execute( ICER );
        #endif
        }

        virtual void dispose()
        {
            /*
             * NOTE
             * referenceCnt, interrupts, create & _criticalCnt intentionally not
             * reset! _criticalCnt counts the nesting of enterCriticalSection()
             * and leaveCriticalSection(), which always come in pairs, so it is 0
             * outside a critical section. the primitives call dispose() inside
             * their own: a reset there made leaveCriticalSection() count past 0,
             * ISER was never written back and the registered IRQs stayed off
             */
            owner_p      = nullptr;
            recursionCnt = 0;
        }

        void dispose( bool unregisterIRQn )
        {
            object::dispose();

            if( unregisterIRQn )
            {
                interrupts = false;

            #if ( mP_NVIC_MAX_IxER == 0 )
                ICER = 0;
            #else
                mP_INIT_ARRAY<uint32_t, mP_NVIC_MAX_IxER, 0>::execute( ICER );
            #endif
            }

        }

        mP_INLINE
        uint32_t enterCriticalSection()
        {
            uint32_t handle = mC::lock::lockGeneric( lockPriority );

            /*
             * optimization for objects not using interrupts
             */
            if( interrupts )
            {

                LockCore()
                {

                    if( ++_criticalCnt == 1 )
                    {
                    #if ( mP_NVIC_MAX_IxER == 0 )
                        ISER        = ( *nvicISER_p & ICER );
                        *nvicICER_p = ICER;
                    #else
                        mP_NVIC_BACKUP <mP_NVIC_MAX_IxER>::execute( ICER, ISER );
                        mP_NVIC_DISABLE<mP_NVIC_MAX_IxER>::execute( ICER );
                    #endif
                    }

                }
                UnlockCore();

            }

            return( handle );
        }

        mP_INLINE
        void leaveCriticalSection( uint32_t handle )
        {
            /*
             * optimization for objects not using interrupts
             */
            if( interrupts )
            {

                LockCore()
                {

                    if( --_criticalCnt == 0 )
                    {
                    #if ( mP_NVIC_MAX_IxER == 0 )
                        *nvicISER_p = ISER;
                    #else
                        mP_NVIC_RESTORE<mP_NVIC_MAX_IxER>::execute( ISER );
                    #endif
                    }

                } }
                /*
                UnlockCore();
                * minor optimization:
                * not needed since unlockGeneric will also unlock the core
                */

            }

            mC::lock::unlockGeneric( handle );
        }

        void enableCoreLock()
        {
            LockCore()
            {
                lockPriority = mC::lock::CLP;
            }
            UnlockCore();
        }

        void disableCoreLock()
        {
            LockCore()
            {
                lockPriority = mC::lock::SHP;
            }
            UnlockCore();
        }

        bool isSingleInstance()
        {
            return( referenceCnt == 1 );
        }

    private:
        uint32_t _criticalCnt;
};

/*
 * the memory of a control block inside the object that uses it, for the values
 * mP::integral and mP::countdown: a copy of a value is a new value, so its
 * block is never shared and lives exactly as long as the value. aligned to 4
 * like every block of the heap - a 64 bit value needs no more on these cores
 */
template<class T>
struct embedded
{
    alignas( 4 ) uint8_t block[sizeof( T )];
};

/**
 * class inline functions
 *******************************************************************************
 */

/**
 * namespace end
 *******************************************************************************
 */
};  // namespace mC
};  // namespace microPlasma

#endif

