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
 * the microPlasma kernel
 *
 ******************************************************************************/

/**
 * include files
 *******************************************************************************
 */
#include "microPlasma.hpp"

/**
 * namespace
 *******************************************************************************
 */
namespace microPlasma
{
/**
 * global/public constants
 *******************************************************************************
 */

/**
 * global variables
 *******************************************************************************
 */
#ifndef __ICCARM__
/*
 * gcc: the variables of the heap, defined once here instead of inline in
 * 01_mC_heap.hpp - see the NOTE at heap::_head_p there. the conditions are
 * those of the declarations
 */
#if ( mP_HEAP_SIZE > 0 )
mC::heap::memlnk_t *mC::heap::_head_p __attribute__((section(".noinit")));

#if ( mP_USER_PROVIDED_HEAP == 0 )
uint8_t             mC::heap::heapMemory[mP_HEAP_SIZE] __attribute__((section(".noinit")));
#endif

#if ( mP_ENABLE_HEAP_ANALYSIS != 0 )
size_t              mC::heap::MaxUsedHeap     __attribute__((section(".noinit")));
size_t              mC::heap::MinFreeHeap     __attribute__((section(".noinit")));
size_t              mC::heap::CurrentUsedHeap __attribute__((section(".noinit")));
size_t              mC::heap::CurrentFreeHeap __attribute__((section(".noinit")));
#if ( mP_ENABLE_STATIC_RECYCLE != 0 )
size_t              mC::heap::MaxPoolHeap     __attribute__((section(".noinit")));
size_t              mC::heap::CurrentPoolHeap __attribute__((section(".noinit")));
#endif
#endif
#endif

#if ( mP_ENABLE_STATIC_RECYCLE != 0 )
mC::heap::spool     mC::heap::_spool __attribute__((section(".noinit")));
#endif
#endif

/**
 * local types
 *******************************************************************************
 */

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
#ifdef mP_SCHEDULER_ANALYSIS
static uint32_t *_task_tick_p = (uint32_t *) (mP_SCHEDULER_TICK);
static uint32_t *_task_id_p   = (uint32_t *) (mP_SCHEDULER_ID);
static uint32_t *_core_tick_p = (uint32_t *) (mP_SCHEDULER_CORE);
static uint32_t  _task_idx    = 0;
#endif

/**
 * local prototypes
 *******************************************************************************
 */

/**
 * interface / public methods
 *******************************************************************************
 */

/**
 * local functions / protected/private methods
 *******************************************************************************
 */     
extern "C" mP_NOSAVE uint32_t *Scheduler( uint32_t *stack_p )        // mP_NOSAVE: see 04_mC_microCore.hpp
{
    /*
     * explicitly clear the PendSV pending bit
     */
    mC::microCore::clearScheduler();

    LockCore()
    {
        mC::microCore::mccb *mccb_p = mC::microCore::_mccb_p;
        mC::task            *task_p = mccb_p->activeTask_p;
        uint32_t             priority;                      // the new priority

        /*
         * store the stackpointer of the currently active task
         */
        task_p->stackPointer_p = stack_p;

        /*
         * update state of currently active task
         * since the currently active task might have been suspended
         * only do so if it's state is running
         */
        if( task_p->state == mT::state::ACTIVE )
        {
            task_p->state =  mT::state::READY;
        }

    #if ( mP_SUPPORT_MUTEX == 0 )
        /*
         * determine the priority to activate
         * NOTE
         * __CLZ returns 32 if it's argument is 0. 32 is the idle task's priority.
         */
        priority = __CLZ( mccb_p->readyMask );
        task_p   = mccb_p->readyList[priority].GetHead();

        /*
         * determine whether the new task is waiting to lock an object
         */
        mC::object *blocker_p = task_p->blocker_p;

        while( blocker_p != nullptr )
        {
            
            if( blocker_p->owner_p == nullptr )
            {
                /*
                 * the object has already been unlocked,
                 * therefore the task is not pending on the object anymore
                 * and will be trying to acquire the object after beeing scheduled
                 */
                task_p->blocker_p = nullptr; break;
            }
            
            if( (blocker_p->owner_p)->state >= mT::state::DELETED )
            {
                /*
                 * special case where a task was deleted or suspended while holding a lock:
                 * the lock of the owning task is broken, because it is not allowed to hold a lock in this state
                 */
                blocker_p->recursionCnt = 0;
                blocker_p->owner_p      = nullptr;
                task_p->blocker_p       = nullptr; break;
            }

            /*
             * move on down the list
             */
            task_p    = blocker_p->owner_p;
            blocker_p = task_p->blocker_p;
        }
    #else
        uint32_t  readyMask   = mC::microCore::_mccb_p->readyMask;
        priority              = __CLZ( readyMask );

        /*
         * NOTE
         * candidate_p and task_p are deliberately two different things:
         * candidate_p is the entry taken from readyList[priority] and is
         * therefore always a member of that list, while task_p is the
         * position of the chain walk and points at an owner of ANY
         * priority once the walk has descended. only candidate_p may be
         * handed to readyList[priority].GetNext().
         */
        mC::task *candidate_p = mccb_p->readyList[priority].GetHead();
        task_p                = candidate_p;

        /*
         * determine whether the new task is waiting to lock an object
         */
        mC::object *blocker_p = task_p->blocker_p;

        while( blocker_p != nullptr )
        {

            if( blocker_p->owner_p == nullptr )
            {
                /*
                 * the object has already been unlocked,
                 * therefore the task is not pending on the object anymore
                 * and will be trying to acquire the object after beeing scheduled
                 */
                task_p->blocker_p = nullptr; break;
            }
            
            if( (blocker_p->owner_p)->state == mT::state::DELETED )
            {
                /*
                 * special case where a task was deleted while holding a lock or a mutex:
                 * the lock/mutex of the owning task is broken, because it is not allowed to hold a lock/mutex in this state
                 */
                blocker_p->recursionCnt = 0;
                blocker_p->owner_p      = nullptr;
                task_p->blocker_p       = nullptr; break;
            }
            
            if( (blocker_p->owner_p)->state > mT::state::DELETED )
            {

                if( ( blocker_p->create & mC::create::mutex ) == 0 )
                {
                    /*
                     * special case where a task was suspended while holding a lock:
                     * the lock of the owning task is broken, because it is not allowed to hold a lock in this state
                     */
                    blocker_p->recursionCnt = 0;
                    blocker_p->owner_p      = nullptr;
                    task_p->blocker_p       = nullptr; break;
                }
                else
                {
                    /*
                     * special case where a task was suspended while holding a mutex:
                     * find the next task to execute
                     *
                     * NOTE
                     * this advances the CANDIDATE, not the chain walk. the
                     * remaining entries of readyList[priority] are examined
                     * first, only then the next priority is entered. the
                     * walk restarts at the new candidate.
                     */
                    if( candidate_p = mccb_p->readyList[priority].GetNext( candidate_p ); candidate_p == nullptr )
                    {
                        readyMask  &= mC::microCore::mccb::getPriorityClrMask( priority );
                        priority    = __CLZ( readyMask );
                        candidate_p = mccb_p->readyList[priority].GetHead();
                    }

                    task_p    = candidate_p;
                    blocker_p = task_p->blocker_p; continue;
                }

            }

            /*
             * move on down the list
             */
            task_p    = blocker_p->owner_p;
            blocker_p = task_p->blocker_p;
        }
    #endif

        /*
         * rotate the ready list of the active task so tasks of equal priority share their runtime
         *
         * NOTE
         * rotation does not need to check for an empty list,
         * because the list contains at least one object
         */
        mccb_p->readyList[priority].RotateNoCheck<>();

        /*
         * task_p now holds the new task to activate,
         * setup the newly activated task
         */
        task_p->state          = mT::state::ACTIVE;
        mccb_p->activeTask_p   = task_p;
        mccb_p->activePriority = priority;
    #if ( mP_ENABLE_TIMESLICE != 0 )
        mccb_p->timeslice      = mP_ENABLE_TIMESLICE;   // a fresh slice for the new task
    #endif

    #ifdef mP_SCHEDULER_ANALYSIS
    #if ( mP_SUPPORT_TASK_NAME >= 4 )
        _task_id_p  [_task_idx] = *( (uint32_t *) task_p->name );
    #else
        _task_id_p  [_task_idx] = task_p->id;
    #endif
        _task_tick_p[_task_idx] =
        *_core_tick_p           = DWT->CYCCNT;
        _task_idx               = ( _task_idx < mP_SCHEDULER_ANALYSIS - 1 ) ? _task_idx + 1 : 0;
    #endif

        /*
         * get the stackpointer of the active task
         */
        stack_p = task_p->stackPointer_p;
    }
    UnlockCore();

    return( stack_p );  // for the underlying assembly function
}

/*
 * in tickless mode SysTick belongs to the user, who drives the kernel with
 * mP::kernel::ExecuteTick() instead. the handler is therefore NOT defined
 * here, so the application is free to install its own
 */
#if ( mP_TICKLESS_MODE == 0 )
extern "C" void SysTick_Handler()
{
    mC::microCore::executeTick();
}
#endif

#if ( ( mP_HEAP_SIZE > 0 ) && ( mP_EXTERNAL_HEAP_INIT != 0 ) )
extern "C" void HeapInit()
{
    mC::heap::initialize();
}
#endif

/**
 * namespace end
 *******************************************************************************
 */
};  // namespace microPlasma

/**
 * globally overloaded operators
 *******************************************************************************
 */

/*
 * these operators are compiled for EVERY toolchain, including IAR.
 *
 * IAR's DLib brings its own thread safe operator new, protected by the system
 * lock in src/syslockIAR.cpp - but that lock IS lockScheduler() plus a
 * recursion count, so routing through microPlasma's own operator new reaches
 * the same protection without the counter. one code path for every toolchain,
 * and strictly cheaper.
 *
 * src/syslockIAR.cpp therefore becomes OPTIONAL. it is still needed when
 * foreign code calls malloc()/free() directly, for DLib internal allocations
 * (streams, locale), and for APPLICATION function local statics that two tasks
 * may initialize at the same time. microPlasma's own magic statics need no
 * such lock: all of them sit inside LockScheduler() already (memalloc() and
 * staticalloc() in 01_mC_heap.hpp)
 */
#if ( mP_APPLICATION_HEAP > 1 )
extern uint8_t             applicationHeap[mP_APPLICATION_HEAP];
static mC::heap::memlnk_t *__heapHead_p = nullptr;

static mC::heap::memlnk_t*& __heapInitialize()
{

    if( __heapHead_p == nullptr )
    {
        __heapHead_p  =  mC::heap::heapInitialize( applicationHeap, mP_APPLICATION_HEAP );
    }

    return( __heapHead_p );
}

#endif

#if ( mP_APPLICATION_HEAP >= 1 ) && ( mP_GARBAGE_COLLECTION != 0 )
static mC::heap::gc _gc( []     // no capture-default at namespace scope, and nothing to capture
{
    void *mem_p = _gc.remove();

    if( mem_p == nullptr )
    {
        return( false );
    }

    #if ( mP_APPLICATION_HEAP == 1 )
        free( mem_p );
    #else
        mC::heap::heapFree( mem_p, __heapHead_p );
    #endif

    return( true );
} );

#endif

void *operator new( size_t s )
{
#if ( mP_APPLICATION_HEAP == 0 )
    return( mC::heap::memalloc( s ) );
#elif ( mP_APPLICATION_HEAP == 1 )
    void *p;

	LockScheduler()
	{
		p = malloc( s );
	}
	UnlockScheduler();

	return( p );
#else
    void *mem_p;

    LockScheduler()
    {
        static mC::heap::memlnk_t*& head_pp = __heapInitialize();
        mem_p = mC::heap::heapAlloc( head_pp, s );
    }
    UnlockScheduler();

    return( mem_p );
#endif
}

void operator delete( void *p )
{
    /*
     * the standard REQUIRES a deallocation function to accept a null pointer
     * and do nothing. the compiler is allowed to emit no guard of its own for
     * a delete-expression, and ICCARM does not - so without this, an ordinary
     * "delete _ptr;" on an already empty member faults
     */
    if( p == nullptr )
    {
        return;
    }

#if ( mP_APPLICATION_HEAP == 0 )
    mC::heap::memfree( p );
#elif ( mP_APPLICATION_HEAP == 1 )
	LockScheduler()
	{
    #if ( mP_GARBAGE_COLLECTION == 0 )
        free( p );
    #else
        _gc.add( p );
    #endif
	}
	UnlockScheduler();
#else
    LockScheduler()
    {
    #if ( mP_GARBAGE_COLLECTION == 0 )
        mC::heap::heapFree( p, __heapHead_p );
    #else
        _gc.add( p );
    #endif
    }
    UnlockScheduler();
#endif
}

void  operator delete  ( void *p, size_t ) { operator delete( p );        }
void  operator delete[]( void *p )         { operator delete( p );        }
void  operator delete[]( void *p, size_t ) { operator delete( p );        }
void *operator new[]   ( size_t s )        { return( operator new( s ) ); }


/*
 * NOTE
 * static_new() and renew() live OUTSIDE the guard above on purpose.
 * they are declared unconditionally in microPlasma.hpp, so they must be
 * defined in every configuration - with __ICCARM__ and
 * mP_APPLICATION_HEAP == 1 the guard above excludes operator new/delete
 * (DLib provides them), but not these two.
 * their mP_APPLICATION_HEAP == 1 branch only needs malloc/free and
 * LockScheduler(), nothing from the guarded block.
 */
void *static_new( size_t s )
{
#if ( mP_APPLICATION_HEAP == 0 )
    return( mC::heap::staticalloc( s ) );
#elif ( mP_APPLICATION_HEAP == 1 )
    void *p;

	LockScheduler()
	{
		p = malloc( s );
	}
	UnlockScheduler();

	return( p );
#else
    void *mem_p;

    LockScheduler()
    {
        static mC::heap::memlnk_t*& head_pp = __heapInitialize();
        mem_p = mC::heap::heapStaticAlloc( head_pp, s );
    }
    UnlockScheduler();

    return( mem_p );
#endif
}

extern "C" void *renew( void *p, size_t ns )
{
#if ( mP_APPLICATION_HEAP == 0 )
    return( mC::heap::memrealloc( p, ns ) );
#elif ( mP_APPLICATION_HEAP == 1 )
	LockScheduler()
	{
        free( p );
		p = malloc( ns );
	}
	UnlockScheduler();

	return( p );
#else
    void *mem_p;

    LockScheduler()
    {
        mC::heap::heapFree( p, __heapHead_p );
        mem_p = mC::heap::heapAlloc( __heapHead_p, ns );
    }
    UnlockScheduler();

    return( mem_p );
#endif
}


namespace microPlasma
{

    void mP::kernel::AddHeapMemory( void * const mem_p, size_t size )
    {

        if( ( mem_p == nullptr ) || ( size == 0 ) )
        {
            return;
        }

    #if ( mP_APPLICATION_HEAP == 0 )
        mC::heap::addmemory( mem_p, size );
    #elif ( mP_APPLICATION_HEAP != 1 )
        void *address_p = ( (uint8_t *) mC::heap::heapInitialize( mem_p, size ) ) + mC::heap::OVERHEAD;

        LockScheduler()
        {
            mC::heap::heapFree( address_p, __heapInitialize() );
        }
        UnlockScheduler();
    #endif
    }

};
