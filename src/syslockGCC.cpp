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
 * GCC system lock implementation adapted to microPlasma
 *
 *******************************************************************************
 *
 * the counterpart of src/syslockIAR.cpp for newlib and libstdc++, and just as
 * OPTIONAL as that one: microPlasma itself needs neither. its own operator new
 * takes LockScheduler() directly (microPlasma.cpp), and its own function local
 * statics all sit inside LockScheduler() already (memalloc() and staticalloc()
 * in 01_mC_heap.hpp).
 *
 * add this file when APPLICATION code needs the same two guarantees IAR
 * projects get from DLib:
 *
 *   1. malloc() / free() called DIRECTLY - from C code, from a third party
 *      library, from newlib internals such as strdup or the stream buffers.
 *      those bypass operator new and are otherwise unprotected.
 *
 *   2. function local statics in application code. two tasks entering
 *      "static Foo instance;" for the first time at the same moment would
 *      otherwise both run the constructor. on bare metal arm-none-eabi the
 *      libstdc++ guard functions are single threaded stubs, so without this
 *      file there is NO protection at all - unlike on IAR.
 *
 *******************************************************************************
 *
 * NOTE
 * both locks raise BASEPRI to the scheduler priority and hold it until the
 * matching unlock. for the guard functions that means the whole CONSTRUCTOR of
 * a function local static runs with the scheduler locked. that is the same
 * behaviour IAR projects already have through __iar_Lockdynamiclock, and it is
 * the price of the guarantee - keep such constructors short, and never let one
 * block. see part III of the user manual on what a lock may not span.
 *
 * NOTE
 * defining these symbols works the same way overriding operator new does: the
 * linker resolves them here and never pulls the libsupc++ / newlib member that
 * would otherwise supply them. should a project hit a duplicate symbol, some
 * other symbol from that same archive member is being used as well - then drop
 * this file rather than fighting the linker.
 *
 ******************************************************************************/

/**
 * include files
 *******************************************************************************
 */
#include <cstdint>
#include "microPlasma.hpp"

#if defined( __GNUC__ ) && !defined( __ICCARM__ )

#include <cxxabi.h>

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
struct __syslock_t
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

/*
 * the scheduler must be locked BEFORE the counter is touched: ++count is a
 * read-modify-write, and a task switch between the increment and the lock
 * would let the next caller see count != 1 and enter unlocked.
 * lockScheduler() is idempotent - __set_BASEPRI_MAX only lowers the numeric
 * value - so a nested call returns the already raised value, which is
 * discarded here. BASEPRI stays up until the outermost unlock writes the
 * remembered one back.
 */
static inline void __syslock( __syslock_t& lock )
{
    uint32_t basepri = mC::lock::lockScheduler();

    if( ++lock.count == 1 )
    {
        lock.basepri = (uint16_t) basepri;
    }

}

static inline void __sysunlock( __syslock_t& lock )
{

    if( --lock.count == 0 )
    {
        mC::lock::unlockScheduler( (uint32_t) lock.basepri );
    }

}

/**
 * local variables
 *******************************************************************************
 */

/*
 * newlib holds ONE global malloc lock, and libstdc++ one guard lock - unlike
 * IAR, which hands a separate __iar_Rmtx to every user. two counters instead
 * of one so that a malloc inside a static's constructor nests correctly
 */
static __syslock_t _mallocLock = { 0, 0 };
static __syslock_t _guardLock  = { 0, 0 };

/**
 * local prototypes
 *******************************************************************************
 */


/**
 * interface / public methods
 *******************************************************************************
 */

/*
 * newlib heap lock
 *******************************************************************
 * newlib calls these around every allocation of its own heap. the
 * _reent argument is unused: there is one heap, not one per task
 */
struct _reent;

extern "C" void __malloc_lock( struct _reent * )
{
    __syslock( _mallocLock );
}

extern "C" void __malloc_unlock( struct _reent * )
{
    __sysunlock( _mallocLock );
}

/*
 * C++ function local static guards
 *******************************************************************
 * the guard type comes from the toolchain rather than being spelled
 * out here: it is int on the ARM EABI and int64_t elsewhere, and
 * guessing wrong would corrupt the word next to it.
 *
 * on the ARM EABI bit 0 of the guard marks "initialization complete",
 * which is the byte the compiler generated code tests
 */
namespace __cxxabiv1
{

extern "C" int __cxa_guard_acquire( __guard *g )
{
    __syslock( _guardLock );

    if( *( (volatile char *) g ) != 0 )
    {
        /*
         * somebody else finished the initialization while we waited
         */
        __sysunlock( _guardLock );

        return( 0 );
    }

    /*
     * the lock is deliberately KEPT: the caller now runs the constructor
     * and releases it through __cxa_guard_release() or _abort()
     */
    return( 1 );
}

extern "C" void __cxa_guard_release( __guard *g )
{
    *( (volatile char *) g ) = 1;

    __sysunlock( _guardLock );
}

extern "C" void __cxa_guard_abort( __guard * )
{
    __sysunlock( _guardLock );
}

};  // namespace __cxxabiv1

/**
 * local functions / protected/private methods
 *******************************************************************************
 */

#endif  // defined( __GNUC__ ) && !defined( __ICCARM__ )
