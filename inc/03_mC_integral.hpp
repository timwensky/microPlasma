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
 * microPlasma LEVEL 3: mC::integral
 *
 ******************************************************************************/
#ifndef __mC_integral_HPP__
#define __mC_integral_HPP__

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
template<typename T>
class integral final: public component
{
#if mP_SUPPORT_INTEGRAL_BUFFER <= 1

    public:
        T value;

    public:
        integral( uint32_t option ): component( option ),
                                     value( 0 )
        {
        }

        void dispose() override
        {
            value = 0;

            component::dispose();
        }

#else

    public:
        T        value[mP_SUPPORT_INTEGRAL_BUFFER];
        uint32_t index;

    public:
        integral( uint32_t option ): component( option ),
                                     index( 0 )
        {
            mP_INIT_ARRAY<T, mP_SUPPORT_INTEGRAL_BUFFER, 0>::execute( value );
        }

        void dispose() override
        {
            mP_INIT_ARRAY<T, mP_SUPPORT_INTEGRAL_BUFFER, 0>::execute( value );
            index = 0;

            component::dispose();
        }

#endif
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

