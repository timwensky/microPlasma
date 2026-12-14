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
 * microPlasma LEVEL 3: mC::selector
 *
 ******************************************************************************/
#ifndef __mC_selector_HPP__
#define __mC_selector_HPP__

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
 * a flags object with the bookkeeping of a select on top: which bits are
 * handed out, and the watch entries planted at the sources (see
 * 02_mC_component.hpp). waiting and waking is that of flags, untouched
 */
class selector final: public flags
{
    public:
        uint32_t         used;          // bits handed out to sources
        uint32_t         isrBits;       // of those, the sources fed from an ISR: while any is left, the selector holds the core lock
        uint32_t         aborts;        // Abort() calls on the selector itself, never cleared
        uint32_t         events;        // ABORT and DELETED wakes of attached sources, never cleared - waiters compare both with snapshots
        dll::list<watch> watches;       // the entries this selector planted

    public:
        selector( uint32_t option ): flags( option ),
                                     used( 0 ),
                                     isrBits( 0 ),
                                     aborts( 0 ),
                                     events( 0 )
        {
        }

        /*
         * end of life of the control block, the house pattern: what was
         * planted elsewhere is taken back here, under the lock of release()
         * or of the explicit Dispose(). every entry is unlinked at its source
         * - under the source's lock, an ISR may be waking it right now - and
         * freed. an entry whose source is gone (DELETED) is only freed: its
         * source_p is an identity by then, not a pointer to follow
         */
        void dispose() override
        {

            while( watch *w = watches.GetHead() )
            {

                if( w->result != mT::result::DELETED )
                {
                    component& source = *w->source_p;

                    uint32_t handle = source.enterCriticalSection();
                    {
                        unlink( source, w );
                    }
                    source.leaveCriticalSection( handle );
                }

                watches.Remove( w );
                delete w;
            }

            used    =
            isrBits =
            aborts  =
            events  = 0;

            flags::dispose();
        }

    public:
        /*
         * how a source keeps its watches - the only place the two modes
         * differ. mP_SUPPORT_SELECT == 1: one watch, source.watch_p.
         * mP_SUPPORT_SELECT >= 2: a chain through watch::next_p, newest
         * first, source.watch_p is its head. all four expect the caller to
         * hold the source's critical section
         */
        static bool vacant( const component& source, [[maybe_unused]] const selector *scb_p )   // may this selector attach?
        {
        #if ( mP_SUPPORT_SELECT >= 2 )
            return( find( source, scb_p ) == nullptr );
        #else
            return( source.watch_p == nullptr );
        #endif
        }

        static watch *find( const component& source, const selector *scb_p )        // this selector's entry at the source
        {
            watch *w = source.watch_p;

        #if ( mP_SUPPORT_SELECT >= 2 )
            while( ( w != nullptr ) && ( w->List() != &scb_p->watches ) )
            {
                w = w->next_p;
            }
        #else
            if( ( w != nullptr ) && ( w->List() != &scb_p->watches ) )
            {
                w = nullptr;
            }
        #endif

            return( w );
        }

        static void link( component& source, watch *w )                             // plant an entry
        {
        #if ( mP_SUPPORT_SELECT >= 2 )
            w->next_p = source.watch_p;
        #endif
            source.watch_p = w;
        }

        static void unlink( component& source, watch *w )                           // take this entry out
        {
        #if ( mP_SUPPORT_SELECT >= 2 )
            watch **link_pp = &source.watch_p;

            while( *link_pp != nullptr )
            {

                if( *link_pp == w )
                {
                    *link_pp = w->next_p;
                    return;
                }

                link_pp = &( *link_pp )->next_p;
            }
        #else
            if( source.watch_p == w )
            {
                source.watch_p = nullptr;
            }
        #endif
        }

        /*
         * an entry whose source has been disposed: still in the list, its
         * source_p the identity of the old control block. found by that,
         * never followed - Detach() after DELETED needs it
         */
        watch *orphan( const component *source_p )
        {
            watch *w = watches.GetHead();

            while( ( w != nullptr ) && ( ( w->result != mT::result::DELETED ) || ( w->source_p != source_p ) ) )
            {
                w = w->Next();
            }

            return( w );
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
};  // namespace mC
};  // namespace microPlasma

#endif
