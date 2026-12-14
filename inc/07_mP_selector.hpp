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
 * microPlasma LEVEL 7: mP::selector
 *
 * one object to wait on for several - a flags object whose bits are set by
 * the sources attached to it. a task waits with Wait() on the bits of the
 * sources it cares about, then asks the sources whose bits are set (with
 * timeout 0) whether they are ready. mP::select (level 8) does exactly that.
 *
 * while an attached source holds an item, its bit is set: the source sets
 * it with every item it receives, Attach() sets it once, and mP::select
 * clears it only when it finds the source empty, under the source's lock.
 * so on a selector that mP::select waits on, the application does not
 * clear the bits of those sources itself. an engine of its own on a
 * selector of its own may use the bits as edges: clear them, look at every
 * source, wait
 *
 ******************************************************************************/
#ifndef __mP_selector_HPP__
#define __mP_selector_HPP__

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
class selector final: public flags_t<mC::selector>
{
    private:
        using Self = selector;
        using Core = mC::selector;
        using Base = flags_t<mC::selector>;

    public:
        /*
         * SHORT_LIVED by default, unlike every other handle: a selector is
         * typically local - created, attached, waited on, detached, gone -
         * and a control block that comes and goes belongs to the dynamic end
         * of the heap, not to the static one. pass mT::create::NONE for a
         * selector that lives as long as the system
         */
        selector( mT::create create = mT::create::SHORT_LIVED ): Base( create )
        {
        }

        /*
         * no destructor of its own: the control block takes its entries back
         * in mC::selector::dispose(), when the last handle releases it
         */
        selector( const selector& other ): Base( other )
        {
        }

        selector( selector&& other ): selector( other )
        {
        }

        /*
         * copy-and-swap idiom for handle assignment
         */
        mP_COPY_SWAP( Self, Core )

    public:
        /*
         * hand a bit to a source and plant the watch entry there. 0 if this
         * selector already watches the source (with mP_SUPPORT_SELECT == 1:
         * if any selector does), no bit is left, or there is no memory. the
         * bit is set at once, in case the source holds items already. it is
         * what Wait() and mP::select use - Watch() finds it again
         */
        template<class H>
        uint32_t Attach( H& handle )
        {
            return( attach( *handle.OCB() ) );
        }

        /*
         * several at once, in argument order - so the first gets the lowest
         * free bit. the result is the bits of all of them or-ed; one that
         * failed contributes nothing
         */
        template<class H, class... More>
        uint32_t Attach( H& handle, More&... more )
        {
            uint32_t bits = Attach( handle );

            return( bits | Attach( more... ) );
        }

        /*
         * takes the watch off the source again: its bit is free and cleared. also
         * when the source was disposed meanwhile; a source this selector does not
         * watch changes nothing.
         */
        template<class H>
        void Detach( H& handle )
        {
            detach( *handle.OCB() );
        }

        /*
         * several at once, as Detach( handle ) each.
         */
        template<class H, class... More>
        void Detach( H& handle, More&... more )
        {
            Detach( handle );
            Detach( more... );
        }

        /*
         * the watch this selector planted at a source, nullptr if none: bit,
         * last wake result and abort count live there, mP::select reads them. under the
         * source's lock - with mP_SUPPORT_SELECT >= 2 another task may be
         * chaining its own selector in right now
         */
        template<class H>
        mC::watch *Watch( H& handle )
        {
            mC::component& source = *handle.OCB();
            mC::watch     *w;

            uint32_t cs = source.enterCriticalSection();
            {
                w = Core::find( source, this->_ocb_p );
            }
            source.leaveCriticalSection( cs );

            return( w );
        }

        /*
         * the bits handed out to sources, or-ed.
         */
        uint32_t Used() const
        {
            return( this->_ocb_p->used );
        }

        /*
         * Abort() on the selector itself is counted, so a waiter can tell it
         * from an abort that reached it through one of its sources
         */
        void Abort()
        {
            Core *scb_p = this->_ocb_p;

            uint32_t sh = scb_p->enterCriticalSection();
            {
                ++scb_p->aborts;
            }
            scb_p->leaveCriticalSection( sh );

            Base::Abort();
        }

    private:
        uint32_t attach( mC::component& source )
        {
            Core      *scb_p = this->_ocb_p;
            mC::watch *w     = new mC::watch;       // outside any critical section
            uint32_t   bit   = 0;

            if( w != nullptr )
            {
                uint32_t handle = source.enterCriticalSection();
                {

                    if( Core::vacant( source, scb_p ) )
                    {
                        uint32_t sh = scb_p->enterCriticalSection();
                        {
                            uint32_t free = (uint32_t) ~scb_p->used;

                            if( free != 0 )
                            {
                                bit          = free & ( 0u - free );        // lowest free bit
                                scb_p->used |= bit;
                                scb_p->watches.AddTail( w );

                                if( source.interrupts )
                                {
                                    scb_p->isrBits |= bit;
                                }

                            }

                        }
                        scb_p->leaveCriticalSection( sh );

                        if( bit != 0 )
                        {
                            auto kick = [ scb_p, bit ]( mT::result result )
                            {
                                Base::modify( scb_p, bit, bit );        // "something happened here": the bit, whatever it was

                                if( ( result == mT::result::ABORT ) || ( result == mT::result::DELETED ) )
                                {
                                    release( scb_p );                   // and every waiter hears it, like a direct waiter would
                                }

                            };

                            /*
                             * two words, trivially copyable: std::function keeps
                             * that inside itself, no allocation in the kick path
                             */
                            static_assert( std::is_trivially_copyable<decltype( kick )>::value, "the kick must be trivially copyable" );
                            static_assert( sizeof( kick ) <= 2 * sizeof( void * ), "the kick must fit into std::function's local storage" );

                            w->kick     = kick;
                            w->bit      = bit;
                            w->result   = mT::result::RETRY;
                            w->aborts   = 0;
                            w->source_p = &source;

                            Core::link( source, w );

                            /*
                             * the source is fed from an ISR: the selector's lock
                             * goes up to the core lock, and back down when the
                             * last such source leaves (drop)
                             */
                            if( source.interrupts )
                            {
                                this->EnableCoreLock();
                            }

                            /*
                             * the source may hold items already. its bit is set
                             * as if it had just woken: while an attached source
                             * holds an item, its bit is set
                             */
                            Base::modify( scb_p, bit, bit );

                        }

                    }

                }
                source.leaveCriticalSection( handle );

                if( bit == 0 )
                {
                    delete w;
                }

            }

            return( bit );
        }

        void detach( mC::component& source )
        {
            Core      *scb_p = this->_ocb_p;
            mC::watch *w;

            uint32_t handle = source.enterCriticalSection();
            {

                if( w = Core::find( source, scb_p ); w != nullptr )
                {
                    Core::unlink( source, w );                  // unlinked first: no kick can follow
                }

            }
            source.leaveCriticalSection( handle );

            if( w == nullptr )
            {
                w = scb_p->orphan( &source );                   // the source was disposed meanwhile - the entry is still ours
            }

            if( w != nullptr )
            {
                drop( w );
            }

        }

        /*
         * an ABORT or DELETED at a source: a bit alone cannot reach several
         * waiters - whoever clears it first consumes it - so the event is
         * counted at the selector and every waiter is released with ABORT.
         * each of them then compares the counts with its own snapshots
         */
        static void release( Core *scb_p )
        {
            uint32_t sh = scb_p->enterCriticalSection();
            {
                ++scb_p->events;

                if( mC::microCore::resumeTasklist( *scb_p, mT::result::ABORT ) )
                {
                    mC::microCore::invokeScheduler();
                }

            }
            scb_p->leaveCriticalSection( sh );
        }

        /*
         * the entry is already out of the source - nothing can set its bit
         * again. clear the bit first: once given back, an Attach() may hand it
         * out and set it for its own source. then give the bit back, lower the
         * lock again if this was the last ISR-fed source, free
         */
        void drop( mC::watch *w )
        {
            Core    *scb_p = this->_ocb_p;
            uint32_t bit   = w->bit;
            bool     lower;

            this->Reset( bit );

            uint32_t sh = scb_p->enterCriticalSection();
            {
                scb_p->watches.Remove( w );
                scb_p->used    &= (uint32_t) ~bit;
                lower           = ( scb_p->isrBits & bit ) != 0;
                scb_p->isrBits &= (uint32_t) ~bit;
                lower           = lower && ( scb_p->isrBits == 0 );
            }
            scb_p->leaveCriticalSection( sh );

            if( lower )
            {
                this->DisableCoreLock();                    // back to the level every object starts with: a selector is reused
            }

            delete w;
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
