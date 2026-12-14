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
 * microPlasma LEVEL 3: mC::dynqueue
 *
 ******************************************************************************/
#ifndef __mC_dynqueue_HPP__
#define __mC_dynqueue_HPP__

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
 * core task class
 */
template<class T, uint32_t CHUNK_SIZE, class A>
class dynqueue final: public component, public allocator<A>
{
    public:
        struct entry_t: public sll::node<entry_t>
        {
            T obj[CHUNK_SIZE];
        };

    public:
        sll::list<entry_t> chunkList;
        T                 *inEnd_p;
        T                 *outEnd_p;
        T                 *in_p;
        T                 *out_p;
        uint32_t           cnt;
        dll::list<task>    senderList;

    public:
        dynqueue( uint32_t option ): component( option ),
                                     inEnd_p   ( nullptr ),
                                     outEnd_p  ( nullptr ),
                                     in_p      ( nullptr ),
                                     out_p     ( nullptr ),
                                     cnt       ( 0 )
        {
        }

        void dispose() override
        {

            for( entry_t *del_p = chunkList.RemoveHead(); del_p != nullptr; del_p = chunkList.RemoveHead() )
            {
                this->d( del_p );
            }

            inEnd_p    =
            outEnd_p   =
            in_p       =
            out_p      = nullptr;
            cnt        = 0;

            senderList.Purge();

            component::dispose();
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

