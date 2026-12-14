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
 * microPlasma LEVEL 7: mP::mutex
 *
 ******************************************************************************/
#ifndef __mP_mutex_HPP__
#define __mP_mutex_HPP__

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
 * mutex - the lock you may WAIT inside of
 *
 * mP::lock is released the moment its owner blocks. mP::mutex is not: it is
 * created with mC::create::mutex, and the scheduler explicitly does NOT break
 * it when the owner enters a blocking state - it goes looking for another
 * ready task instead.
 *
 * that is the whole difference, and it decides which one to use:
 *
 *   mP::lock    protects a sequence that does NOT block. blocking inside it
 *               is legal and releases it - sometimes exactly what you want,
 *               see the note on mP::lock.
 *   mP::mutex   protects state that must stay protected WHILE you wait. you
 *               hold it, you send into a full queue, you block - and nobody
 *               else touches the state meanwhile.
 *
 * WHY THIS IS A SWITCH, AND WHAT IT COSTS
 *
 * with mP_SUPPORT_MUTEX == 0 the scheduler needs one comparison: an owner
 * that is not runnable loses the object and the waiter is activated. bounded,
 * predictable, a single branch.
 *
 * with mP_SUPPORT_MUTEX != 0 that comparison splits into three - deleted
 * owner, non runnable owner of a lock, non runnable owner of a mutex - and
 * the last case is the expensive one: the scheduler can no longer just
 * activate the waiter, it has to find a DIFFERENT task to run, possibly
 * walking down the priority levels to the idle task.
 *
 * all of that happens inside PendSV, the one path where determinism matters
 * most. the switch exists so a project that never needs to hold a lock across
 * a blocking call does not pay for the capability. it costs nothing at all
 * for tasks that are not blocked on an object - the chain walk does not run.
 *
 * NOTE
 * the switch does NOT change mP::lock. locks are broken either way. what it
 * enables is that objects carrying mC::create::mutex are KEPT - which is why,
 * with the switch off, this class still compiles but behaves exactly like
 * mP::lock and provides no mutual exclusion across a blocking call.
 *
 * like mP::lock it inherits priority by substitution and has no timeout; see
 * mP::mutexslim for the variant with a timeout and without inheritance.
 */
class mutex final: public object<mC::mutex>
{
    private:
        using Self = mutex;
        using Core = mC::mutex;

    public:
        /*
         * creates a free mutex. create::SHORT_LIVED for a mutex that does not live as
         * long as the system.
         */
        mutex( mT::create create = mT::create::NONE ): object<Core>( create | mC::create::mutex )
        {
        }

        ~mutex()
        {
            object<Core>::release();
        }

        mutex( const mutex& other ): object<Core>( other )
        {
        }

        mutex( mutex&& other ): mutex( other )
        {
        }

        /*
         * copy-and-swap idiom for handle assignment
         */
        mP_COPY_SWAP( Self, Core )

    public:
        /*
         * takes the mutex, as Lock(): returns when the calling task owns it, never
         * otherwise - there is no timeout. a task that already owns it only counts up.
         */
        mP_INLINE
        void Retain() { Lock(); }

        /*
         * gives back one Retain(), as Unlock(); the mutex is free again when every
         * Retain() is given back. a task that does not own it changes nothing.
         */
        mP_INLINE
        void Release() { Unlock(); }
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

