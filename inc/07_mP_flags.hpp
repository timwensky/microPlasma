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
 * microPlasma LEVEL 7: mP::flags
 *
 ******************************************************************************/
#ifndef __mP_flags_HPP__
#define __mP_flags_HPP__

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
 * flags - a set of 32 bits that tasks can wait on
 *
 * unlike the signals of a task, a flags object belongs to no particular task
 * and several tasks may wait on it. Wait() takes a mask and a pattern and
 * returns once the masked bits have reached the requested state:
 *   mT::await::ANY / ALL              wait for the bits to be SET
 *   mT::await::ANY_RESET / ALL_RESET  wait for the bits to be CLEARED
 *
 * with mP_SUPPORT_FLAGS_BUFFER greater than one the object keeps a ring of
 * recent states, so a waiter does not miss a transition that has already been
 * replaced. the ring does NOT detect being lapped.
 *
 * NOTE
 * where one form of Wait() takes a uint32_t and another one result_p in the
 * same place, the other one is a template that takes only uint32_t * or
 * nullptr. so a number - 0 too - goes to the uint32_t form:
 * f.Wait( bits, mT::await::ANY, 0 ) waits with timeout NONE
 */
/*
 * a template over its control block, so that mP::selector can inherit the
 * whole handle with a control block derived from mC::flags. mP::flags itself
 * is the alias at the end of the file - nothing changes for its users
 */
template<class Core>
class flags_t: public object<Core>
{
    private:
        using Self = flags_t;

    public:
        /*
         * creates a flags object with all 32 bits cleared.
         */
        flags_t( mT::create create = mT::create::NONE ): object<Core>( create )
        {
        }

        /*
         * creates a flags object with the bits given set.
         */
        flags_t( uint32_t bits, mT::create create = mT::create::NONE  ): object<Core>( create )
        {
        #if mP_SUPPORT_FLAGS_BUFFER <= 1
            this->_ocb_p->mask = bits;
        #else
            this->_ocb_p->index   = 0;
            this->_ocb_p->mask[0] = bits;
        #endif
        }

        ~flags_t()
        {
            object<Core>::release();
        }

        flags_t( const flags_t& other ): object<Core>( other )
        {
        }

        flags_t( flags_t&& other ): flags_t( other )
        {
        }

        /*
         * copy-and-swap idiom for handle assignment
         */
        mP_COPY_SWAP( Self, Core )

        /*
         * sets the object up anew: Dispose() - waiting tasks get DELETED - then the
         * bits given set, all others cleared.
         */
        void operator () ( uint32_t bits = 0 )
        {
            Core *fcb_p = this->_ocb_p;

            LockScheduler()
            {
                /*
                 * delete the flags
                 */
                Dispose();

                /*
                 * set initial flags
                 */
        #if mP_SUPPORT_FLAGS_BUFFER <= 1
                fcb_p->mask = bits;
        #else
                fcb_p->index   = 0;
                fcb_p->mask[0] = bits;
        #endif
            }
            UnlockScheduler();

        }

        /*
         * sets all 32 bits to bits, as Modify( bits, ~0 ).
         */
        const flags_t& operator = ( uint32_t bits )
        {
            Modify( bits, ~0 );
            return( *this );
        }

        /*
         * as Set( bits ).
         */
        flags_t& operator += ( uint32_t bits )
        {
            Set( bits );
            return( *this );
        }

        /*
         * as Reset( bits ).
         */
        flags_t& operator -= ( uint32_t bits )
        {
            Reset( bits );
            return( *this );
        }

        /*
         * the bits of bits that are set.
         */
        uint32_t operator [] ( uint32_t bits ) const
        {
        #if mP_SUPPORT_FLAGS_BUFFER <= 1
            return( this->_ocb_p->mask & bits );
        #else
            return( this->_ocb_p->mask[this->_ocb_p->index] & bits );
        #endif
        }

        /*
         * waits for every bit of bits to be set; see the full form below.
         */
        mP_INLINE
        mT::result Wait( uint32_t bits )
        {
            return( Wait( bits, bits, mT::await::ALL, nullptr, mT::timeout::INFINITE ) );
        }

        /*
         * as Wait( bits ), with a timeout.
         */
        mP_INLINE
        mT::result Wait( uint32_t bits, uint32_t timeout )
        {
            return( Wait( bits, bits, mT::await::ALL, nullptr, timeout ) );
        }

        /*
         * as Wait( bits, timeout ), with result_p as in the full form.
         */
        mP_INLINE
        mT::result Wait( uint32_t bits, uint32_t *result_p, uint32_t timeout )
        {
            return( Wait( bits, bits, mT::await::ALL, result_p, timeout ) );
        }

        /*
         * waits for the bits of bits, as await says; bits is pattern and mask at once.
         * see the full form below.
         */
        mP_INLINE
        mT::result Wait( uint32_t bits, mT::await await )
        {
            return( Wait( bits, bits, await, nullptr, mT::timeout::INFINITE ) );
        }

        /*
         * as Wait( bits, await ), with a timeout.
         */
        mP_INLINE
        mT::result Wait( uint32_t bits, mT::await await, uint32_t timeout )
        {
            return( Wait( bits, bits, await, nullptr, timeout ) );
        }

        /*
         * as Wait( bits, await ), with result_p as in the full form.
         */
        template<typename R, typename std::enable_if<( std::is_pointer<R>::value || std::is_null_pointer<R>::value ) &&
                                                       std::is_convertible<R, uint32_t *>::value, void>::type* = nullptr>
        mP_INLINE
        mT::result Wait( uint32_t bits, mT::await await, R result_p )
        {
            return( Wait( bits, bits, await, result_p, mT::timeout::INFINITE ) );
        }

        /*
         * as Wait( bits, await ), with result_p and a timeout.
         */
        mP_INLINE
        mT::result Wait( uint32_t bits, mT::await await, uint32_t *result_p, uint32_t timeout )
        {
            return( Wait( bits, bits, await, result_p, timeout ) );
        }

        /*
         * the full form without result_p and timeout.
         */
        mP_INLINE
        mT::result Wait( uint32_t bits, uint32_t mask, mT::await await )
        {
            return( Wait( bits, mask, await, nullptr, mT::timeout::INFINITE ) );
        }

        /*
         * the full form without result_p.
         */
        mP_INLINE
        mT::result Wait( uint32_t bits, uint32_t mask, mT::await await, uint32_t timeout )
        {
            return( Wait( bits, mask, await, nullptr, timeout ) );
        }

        /*
         * the full form without a timeout.
         */
        template<typename R, typename std::enable_if<( std::is_pointer<R>::value || std::is_null_pointer<R>::value ) &&
                                                       std::is_convertible<R, uint32_t *>::value, void>::type* = nullptr>
        mP_INLINE
        mT::result Wait( uint32_t bits, uint32_t mask, mT::await await, R result_p )
        {
            return( Wait( bits, mask, await, result_p, mT::timeout::INFINITE ) );
        }

        /*
         * waits until the bits selected by mask are in the state asked for; returns at
         * once if they are.
         *   ANY        at least one bit of mask has its value in bits
         *   ALL        every bit of mask has its value in bits
         *   ANY_RESET  at least one bit of mask is cleared; bits is not used
         *   ALL_RESET  every bit of mask is cleared; bits is not used
         * a waiting task tests the state it finds when it runs again; a state that
         * was replaced before that is missed. with mP_SUPPORT_FLAGS_BUFFER greater
         * than 1 it also tests the states it missed, as far as the ring reaches.
         * the call clears nothing.
         *   OK       the bits are in the state asked for; *result_p, unless nullptr,
         *            tells which of them (see IMPORTANT)
         *   TIMEOUT  not within timeout ticks; with timeout NONE at once if the bits
         *            are not in that state
         *   ABORT    Abort() on the object, or the waiting task was aborted
         *   DELETED  the object was disposed or set up anew while the task waited
         */
        /*
         * IMPORTANT
         * result_p will NOT return the current state of the flags, instead it returns
         * a flag/a 1 for any flag that IS IN THE REQUESTED STATE
         * example:
         * bits   = 0b11110000
         * mask   = 0b11111111
         * flags  = 0b10011001
         * result = 0b10010110 -> these flags are in the state requested by bits
         */
        mP_INLINE
        mT::result Wait( uint32_t bits, uint32_t mask, mT::await await, uint32_t *result_p, uint32_t timeout )
        {
            mC::task *activeTask_p = mC::microCore::activeTask();
            uint32_t  begin        = mC::microCore::getTicks();
            Core     *fcb_p        = this->_ocb_p;

            if( await < mT::await::ANY_RESET )
            {
                /*
                 * make sure no extra bits are set
                 */
                bits &= mask;
            }
            else
            {
                /*
                 * handle RESET await
                 */
                bits   = 0;
                await -= mT::await::ANY_RESET;
            }

        #if mP_SUPPORT_FLAGS_BUFFER > 1
            uint32_t index = fcb_p->index;      // not under critial section on purpose
        #endif

            do
            {

                uint32_t handle = fcb_p->enterCriticalSection();
                {
                    /*
                     * calculate result
                     */
                #if mP_SUPPORT_FLAGS_BUFFER <= 1

                    uint32_t result = ( mask & fcb_p->mask ) ^ bits;
                    bool     awaited;

                    /*
                     * check signaling state
                     */
                    if( await == mT::await::ANY )
                    {
                        awaited = ( result != mask );
                    }
                    else
                    {
                        awaited = ( result == 0 );
                    }

                #else

                    uint32_t result;
                    bool     awaited;
                    bool     loop;

                    if( await == mT::await::ANY )
                    {

                        do
                        {
                            result = ( mask & fcb_p->mask[index] ) ^ bits;

                            /*
                             * check signaling state
                             */
                            if( awaited = ( result != mask ); awaited )
                            {
                                break;
                            }

                            loop  = ( index != fcb_p->index );                                  // must be evaluated before update of index!
                            index = ( index < mP_SUPPORT_FLAGS_BUFFER - 1 ) ? index + 1 : 0;    // index is now the next expected index value after pending
                        }
                        while( loop );

                    }
                    else
                    {

                        do
                        {
                            result = ( mask & fcb_p->mask[index] ) ^ bits;

                            /*
                             * check signaling state
                             */
                            if( awaited = ( result == 0 ); awaited )
                            {
                                break;
                            }

                            loop  = ( index != fcb_p->index );                                  // must be evaluated before update of index!
                            index = ( index < mP_SUPPORT_FLAGS_BUFFER - 1 ) ? index + 1 : 0;    // index is now the next expected index value after pending
                        }
                        while( loop );

                    }

                #endif  // mP_SUPPORT_FLAGS_BUFFER

                    if( awaited )
                    {
                        /*
                         * set return value
                         */
                        if( result_p != nullptr )
                        {
                            *result_p = ( ( (uint32_t) ~result ) & mask );
                        }

                        /*
                         * waiting succesful
                         */
                        activeTask_p->result = mT::result::OK;
                    }
                    else
                    {
                        /*
                         * wait for flags
                         *
                         * NOTE
                         * out of line, see object::pendingTimeout()
                         */
                        object<Core>::pendingTimeout( fcb_p->pendingList, activeTask_p, timeout, begin, mT::state::WAIT_FLAGS );
                    }

                }
                fcb_p->leaveCriticalSection( handle );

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
         * sets the bits given; the others stay. a change resumes the waiting tasks so
         * they can test it.
         */
        mP_INLINE
        void Set( uint32_t bits )
        {
            Modify( bits, bits );
        }

        /*
         * clears the bits given, all of them by default; the others stay. a change
         * resumes the waiting tasks, the ..._RESET forms wait for it.
         */
        mP_INLINE
        void Reset( uint32_t bits = (uint32_t) ~0 )
        {
            Modify( 0, bits );
        }

        /*
         * sets the bits of set and clears those of reset in one step; a bit in both
         * is set.
         */
        mP_INLINE
        void SetReset( uint32_t set, uint32_t reset )
        {
            Modify( set, set | reset );
        }

        /*
         * gives the bits selected by mask the value they have in bits, in one step;
         * the others stay. a change resumes the waiting tasks so they can test it.
         */
        mP_INLINE
        void Modify( uint32_t bits, uint32_t mask )
        {
            modify( this->_ocb_p, bits, mask );
        }

        /*
         * the body of Modify() on a bare control block - mP::selector's kick
         * calls this with the block it captured, without holding a handle
         */
        mP_INLINE
        static void modify( Core *fcb_p, uint32_t bits, uint32_t mask )
        {
            /*
             * make sure no extra bits are set
             */
            bits &= mask;

            uint32_t handle = fcb_p->enterCriticalSection();
            {
            #if mP_SUPPORT_FLAGS_BUFFER <= 1

                mask  = ( fcb_p->mask & (uint32_t) ~mask );     // reset bits
                mask |= bits;                                   // set bits

                /*
                 * resume task list if any flags have changed
                 */
                if( fcb_p->mask != mask )
                {
                    fcb_p->mask  = mask;

                    /*
                     * the waiting tasks test the changed flags
                     *
                     * NOTE
                     * out of line, see object::retryTasklist(), and only called when
                     * a task waits or a selector watches: nobody would be woken
                     * otherwise
                     */
                #if ( mP_SUPPORT_SELECT != 0 )
                    if( ( fcb_p->pendingList.GetHead() != nullptr ) || ( fcb_p->watch_p != nullptr ) )
                #else
                    if( fcb_p->pendingList.GetHead() != nullptr )
                #endif
                    {
                        object<Core>::retryTasklist( *fcb_p );
                    }

                }

            #else

                uint32_t index = fcb_p->index;
                uint32_t m     = fcb_p->mask[index];

                mask  = ( m & (uint32_t) ~mask );               // reset bits
                mask |= bits;                                   // set bits

                if( m != mask )
                {
                    index              = ( index < mP_SUPPORT_FLAGS_BUFFER - 1 ) ? index + 1 : 0;
                    fcb_p->mask[index] = mask;
                    fcb_p->index       = index;

                    /*
                     * the waiting tasks test the changed flags
                     *
                     * NOTE
                     * out of line, see object::retryTasklist(), and only called when
                     * a task waits or a selector watches: nobody would be woken
                     * otherwise
                     */
                #if ( mP_SUPPORT_SELECT != 0 )
                    if( ( fcb_p->pendingList.GetHead() != nullptr ) || ( fcb_p->watch_p != nullptr ) )
                #else
                    if( fcb_p->pendingList.GetHead() != nullptr )
                #endif
                    {
                        object<Core>::retryTasklist( *fcb_p );
                    }

                }

            #endif

            }
            fcb_p->leaveCriticalSection( handle );

            /*
             * task scheduling happens here
             *****************************************************************************
             */

        }

        /*
         * a rendezvous: sets bits - the calling task's share - and then waits until
         * every bit of mask is set, as Wait( mask, ALL, timeout ). same results.
         */
        mT::result SynchronizeTasks( uint32_t bits, uint32_t mask, uint32_t timeout )
        {
            Set( bits );
            return( Wait( mask, mT::await::ALL, timeout ) );
        }

        /*
         * as Set( bits ).
         */
        void SetFromISR( uint32_t bits )
        {
            Set( bits );
        }

        /*
         * as Reset( bits ).
         */
        void ResetFromISR( uint32_t bits )
        {
            Reset( bits );
        }

        /*
         * as Modify( bits, mask ).
         */
        void ModifyFromISR( uint32_t bits, uint32_t mask )
        {
            Modify( bits, mask );
        }

        /*
         * as the full Wait() with timeout NONE, on the current state only: OK, or
         * TIMEOUT when the bits are not in the state asked for.
         */
        mT::result WaitFromISR( uint32_t bits, uint32_t mask, mT::await await, uint32_t *result_p )
        {
            Core *fcb_p = this->_ocb_p;
            mT::result returnResult;

            if( await < mT::await::ANY_RESET )
            {
                /*
                 * make sure no extra bits are set
                 */
                bits &= mask;
            }
            else
            {
                /*
                 * handle RESET await
                 */
                bits   = 0;
                await -= mT::await::ANY_RESET;
            }

            uint32_t handle = fcb_p->enterCriticalSection();
            {
                /*
                 * calculate result
                 */
                #if mP_SUPPORT_FLAGS_BUFFER <= 1

                    uint32_t result = ( mask & fcb_p->mask ) ^ bits;
                    bool     awaited;

                    /*
                     * check signaling state
                     */
                    if( await == mT::await::ANY )
                    {
                        awaited = ( result != mask );
                    }
                    else
                    {
                        awaited = ( result == 0 );
                    }

                #else

                    uint32_t result = ( mask & fcb_p->mask[fcb_p->index] ) ^ bits;
                    bool     awaited;

                    /*
                     * check signaling state
                     * NOTE
                     * no buffer walk here: WaitFromISR does not block,
                     * therefore only the most recent entry is relevant
                     */
                    if( await == mT::await::ANY )
                    {
                        awaited = ( result != mask );
                    }
                    else
                    {
                        awaited = ( result == 0 );
                    }

                #endif  // mP_SUPPORT_FLAGS_BUFFER

                if( awaited )
                {
                    /*
                     * set return value
                     */
                    if( result_p != nullptr )
                    {
                        *result_p = ( ( (uint32_t) ~result ) & mask );
                    }

                    /*
                     * waiting succesful
                     */
                    returnResult = mT::result::OK;
                }
                else
                {
                    /*
                     * waiting not successful
                     */
                    returnResult = mT::result::TIMEOUT;
                }

            }
            fcb_p->leaveCriticalSection( handle );

            /*
             * return the result
             */
            return( returnResult );
        }

        /*
         * all 32 bits.
         */
        uint32_t Get() const
        {
        #if mP_SUPPORT_FLAGS_BUFFER <= 1
            return( this->_ocb_p->mask );
        #else
            return( this->_ocb_p->mask[this->_ocb_p->index] );
        #endif
        }

        /*
         * true when every bit of bits is set.
         */
        bool IsSet( uint32_t bits ) const
        {
        #if mP_SUPPORT_FLAGS_BUFFER <= 1
            return( ( this->_ocb_p->mask & bits ) == bits );
        #else
            return( ( this->_ocb_p->mask[this->_ocb_p->index] & bits ) == bits );
        #endif
        }

        /*
         * true when every bit of bits is cleared.
         */
        bool IsReset( uint32_t bits ) const
        {
        #if mP_SUPPORT_FLAGS_BUFFER <= 1
            return( ( this->_ocb_p->mask & bits ) == 0 );
        #else
            return( ( this->_ocb_p->mask[this->_ocb_p->index] & bits ) == 0 );
        #endif
        }

        /*
         * true when every bit of mask has its value in bits.
         */
        bool IsMasked( uint32_t bits, uint32_t mask ) const
        {
            bits &= mask;

        #if mP_SUPPORT_FLAGS_BUFFER <= 1
            return( ( this->_ocb_p->mask & mask ) == bits );
        #else
            return( ( this->_ocb_p->mask[this->_ocb_p->index] & mask ) == bits );
        #endif
        }

        /*
         * true when at least one bit of bits is set.
         */
        bool IsAnySet( uint32_t bits ) const
        {
        #if mP_SUPPORT_FLAGS_BUFFER <= 1
            return( ( this->_ocb_p->mask & bits ) != 0 );
        #else
            return( ( this->_ocb_p->mask[this->_ocb_p->index] & bits ) != 0 );
        #endif
        }

        /*
         * true when at least one bit of bits is cleared.
         */
        bool IsAnyReset( uint32_t bits ) const
        {
        #if mP_SUPPORT_FLAGS_BUFFER <= 1
            return( ( this->_ocb_p->mask & bits ) != bits );
        #else
            return( ( this->_ocb_p->mask[this->_ocb_p->index] & bits ) != bits );
        #endif
        }

        /*
         * resumes every waiting task with ABORT; the bits stay.
         */
        void Abort()
        {
            Core *fcb_p = this->_ocb_p;

            uint32_t handle = fcb_p->enterCriticalSection();
            {
                /*
                 * release all pending tasks
                 */
                if( mC::microCore::resumeTasklist( *fcb_p, mT::result::ABORT ) )
                {
                    mC::microCore::invokeScheduler();
                }

            }
            fcb_p->leaveCriticalSection( handle );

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
         * resumes every waiting task with DELETED and clears all bits. the handles
         * stay valid; the object can be used again.
         */
        static void Dispose( flags_t *flags_p )
        {
            Core *fcb_p = flags_p->_ocb_p;

            uint32_t handle = fcb_p->enterCriticalSection();
            {
                /*
                 * release all pending tasks
                 */
                if( mC::microCore::resumeTasklist( *fcb_p, mT::result::DELETED ) )
                {
                    mC::microCore::invokeScheduler();
                }

                /*
                 * re-initialize control block
                 */
                fcb_p->dispose();
            }
            fcb_p->leaveCriticalSection( handle );

        }

        /*
         * as Dispose( &aFlag ).
         */
        static void Dispose( flags_t& aFlag )
        {
            Dispose( &aFlag );
        }

};

/*
 * the handle everybody uses - unchanged in name and behaviour
 */
using flags = flags_t<mC::flags>;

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

