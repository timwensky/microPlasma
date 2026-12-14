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
 * IAR system lock implementation adapted to microPlasma
 *
 ******************************************************************************/

/**
 * include files
 *******************************************************************************
 */
#include <cstdint>
#include <yvals.h>
#include "microPlasma.hpp"

#if _MULTI_THREAD       // used in multi thread supported libraries only
#include "DLib_Threads.h"

/**
 * namespace
 *******************************************************************************
 */

/**
 * global/public constants
 *******************************************************************************
 */

/**
 * global variables
 *******************************************************************************
 */

/**
 * local types
 *******************************************************************************
 */
__packed struct __syslock_t
{
    uint16_t count;
    uint16_t basepri;
};

/**
 * local/protected/private constants
 *******************************************************************************
 */

/**
 * local macros
 *******************************************************************************
 */

/**
 * local inline functions
 *******************************************************************************
 */

/**
 * local variables
 *******************************************************************************
 */

/**
 * local prototypes
 *******************************************************************************
 */

/**
 * interface / public methods
 *******************************************************************************
 */
extern "C"
{

/*
 * __iar_system_Mtxinit()
 *******************************************************************
 */
__ATTRIBUTES void __iar_system_Mtxinit( __iar_Rmtx *m )
{
    __syslock_t *lock = (__syslock_t *) m;

    lock->count   = 0;
    lock->basepri = 0;
}

/*
 *  __iar_system_Mtxdst()
 *******************************************************************
 */
__ATTRIBUTES void __iar_system_Mtxdst( __iar_Rmtx * )
{
    // nothing to do
}

/*
 *  __iar_system_Mtxlock()
 *******************************************************************
 */
__ATTRIBUTES void __iar_system_Mtxlock( __iar_Rmtx *m )
{
    __syslock_t *lock    = (__syslock_t *) m;
    uint32_t     basepri = mC::lock::lockScheduler();

    /*
     * the scheduler must be locked BEFORE the counter is touched:
     * ++count is a read-modify-write, and a task switch between the
     * increment and the lock would let the next caller see count != 1
     * and enter unlocked.
     * lockScheduler() is idempotent - __set_BASEPRI_MAX only lowers the
     * numeric value - so a nested call returns the already raised value,
     * which is discarded here. BASEPRI stays up until the outermost
     * __iar_system_Mtxunlock() writes the remembered one back.
     */
    if( ++lock->count == 1 )
    {
        lock->basepri = (uint16_t) basepri;
    }

}

/*
 *  __iar_system_Mtxunlock()
 *******************************************************************
 */
__ATTRIBUTES void __iar_system_Mtxunlock( __iar_Rmtx *m )
{
    __syslock_t *lock = (__syslock_t *) m;

    if( --lock->count == 0 )
    {
        mC::lock::unlockScheduler( (uint32_t) lock->basepri );
    }

}

__ATTRIBUTES void __iar_Initdynamiclock( __iar_Rmtx *m )
{
    __iar_system_Mtxinit( m );
}

__ATTRIBUTES void __iar_Dstdynamiclock(__iar_Rmtx *m )
{
}

__ATTRIBUTES void __iar_Lockdynamiclock( __iar_Rmtx *m )
{
    __iar_system_Mtxlock( m );
}

__ATTRIBUTES void __iar_Unlockdynamiclock( __iar_Rmtx *m )
{
    __iar_system_Mtxunlock( m );
}

};                      // extern "C"


/**
 * local functions / protected/private methods
 *******************************************************************************
 */

/**
 * namespace end
 *******************************************************************************
 */

#endif                  // _MULTI_THREAD
