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
 * microPlasma LEVEL 2: mC::component
 *
 ******************************************************************************/
#ifndef __mC_component_HPP__
#define __mC_component_HPP__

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
#if ( mP_SUPPORT_SELECT != 0 )

class component;

/*
 * a watch entry: one mP::selector attached to one component. owned by the
 * selector that planted it; the component only points at it. kick is set by
 * the selector and called by microCore on every wake with the wake's result -
 * what it does is nobody's business but the selector's (mP::selector::Attach).
 * what happened stays behind in result and aborts, for whoever wakes up
 */
struct watch: public dll::node<watch>
{
    std::function<void ( mT::result )> kick;        // "something happened here", and what
    uint32_t                           bit;         // this component's bit in the selector
    mT::result                         result;      // last wake result; DELETED is the last word and sticks (a state)
    uint32_t                           aborts;      // ABORT wakes so far, never cleared: a waiter compares with its own snapshot
    component                         *source_p;    // the component. after DELETED an identity only: compared, never followed
    #if ( mP_SUPPORT_SELECT >= 2 )
    watch                             *next_p;      // the next selector's watch on the same component
    #endif
};

#endif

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
 * core task class
 */
class component: public object
{
    public:
        dll::list<task> pendingList;
    #if ( mP_SUPPORT_SELECT != 0 )
        watch          *watch_p;            // the watcher, nullptr if none - the first of them with mP_SUPPORT_SELECT >= 2
    #endif

    public:
        component( uint32_t option): object( option )
        #if ( mP_SUPPORT_SELECT != 0 )
                                   , watch_p( nullptr )
        #endif
        {
        }

        virtual void dispose() override
        {
            pendingList.Purge();
        #if ( mP_SUPPORT_SELECT != 0 )
            watch_p = nullptr;              // the watchers heard DELETED in the wake before this; nobody walks to them any more
        #endif

            object::dispose();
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

