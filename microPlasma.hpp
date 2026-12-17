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
#ifndef __microPlasma_HPP__
#define __microPlasma_HPP__

/**
 * version
 *******************************************************************************
 * macros rather than constants so a project can branch on them in the
 * preprocessor, e.g. #if ( mP_VERSION_MAJOR >= 2 )
 */
#define mP_VERSION_MAJOR    2
#define mP_VERSION_MINOR    1
#define mP_VERSION_PATCH    0
#define mP_VERSION_STRING   "2.1.0"

/**
 * include files
 *******************************************************************************
 */
#include <cstdint>
#include <cstddef>
#include <functional>
#include <type_traits>

#include "microPlasma_cfg.hpp"

/**
 * global macros
 *******************************************************************************
 * a project may set them in its microPlasma_cfg.hpp instead
 */

/*
 * mP_INLINE forces a function inline, mP_NOINLINE keeps it out of line.
 * mutexslim, mailbox, stack and flags split their operations with the two: the
 * part that does not wait is inlined into every call site, the parts that wait
 * and wake are mP::object<T>::priorityTimeout(), pendingTimeout(), retryTask()
 * and retryTasklist(). semaphore, queue and dynqueue stay whole: a compiler may
 * inline them whole, and split, their rounds with a waiting task became slower
 */
#if defined( __ICCARM__ ) || defined( __CC_ARM ) || defined( __GNUC__ )
    #ifndef mP_INLINE
        #define mP_INLINE               inline __attribute__((always_inline))
    #endif
    #ifndef mP_NOINLINE
        #define mP_NOINLINE             __attribute__((noinline))
    #endif
#else
    #ifndef mP_INLINE
        #define mP_INLINE
    #endif
    #ifndef mP_NOINLINE
        #define mP_NOINLINE
    #endif
#endif

/**
 * namespace
 *******************************************************************************
 */
namespace microPlasma
{
namespace mT
{
/**
 * global types
 *******************************************************************************
 */

/**
 * global constants
 *******************************************************************************
 */

/*
 * object creation options
 *******************************************************************
 */
enum class create: uint32_t
{
    NONE           = 0x0,
    SHORT_LIVED    = 0x1,       // valid for all objects that take one (mP::integral and mP::countdown carry their control block inside and take none), object memory allocation will be done on dynamic heap instead of static heap
    TASK_SUSPENDED = 0x2,       // valid for tasks only, task will be created in supended state and may be resumed afterwards
    TASK_LAUNCH    = 0x4,       // valid for tasks only, task will remain in standby state when deleted & may re-run any time without new parameters
    TASK_RUN_ONCE  = 0x8,       // valid only for tasks with attribute TASK_LAUNCH; aufter running the worker function will be invalidated
    TIMER_ONE_SHOT = 0x10       // valid for timers only, one shot timer (no auto reload)
};

constexpr create operator ~ ( const create a )
{
    return( (create) ~( (uint32_t) a ) );
}

constexpr create operator & ( const create a, const create b )
{
    return( (create) ( (uint32_t) a & (uint32_t) b ) );
}

constexpr create operator & ( const create a, const uint32_t b )
{
    return( (create) ( (uint32_t) a & b ) );
}

constexpr create operator & ( const uint32_t a, const create b )
{
    return( (create) ( a & (uint32_t) b ) );
}

constexpr create operator | ( const create a, const create b )
{
    return( (create) ( (uint32_t) a | (uint32_t) b ) );
}

constexpr create operator | ( const create a, const uint32_t b )
{
    return( (create) ( (uint32_t) a | b ) );
}

constexpr create operator | ( const uint32_t a, const create b )
{
    return( (create) ( a | (uint32_t) b ) );
}

constexpr bool operator == ( const create a, const uint32_t b )
{
    return( (uint32_t) a == b );
}

constexpr bool operator == ( const uint32_t a, const create b )
{
    return(  a == (uint32_t) b );
}

constexpr bool operator != ( const create a, const uint32_t b )
{
    return( (uint32_t) a != b );
}

constexpr bool operator != ( const uint32_t a, const create b )
{
    return(  a != (uint32_t) b );
}

constexpr create& operator += ( create& a, const create b )
{
    a = (create) ( (uint32_t) a | (uint32_t) b ); return( a );
}

constexpr create& operator += ( create& a, const uint32_t b )
{
    a = (create) ( (uint32_t) a | b ); return( a );
}

constexpr uint32_t& operator += ( uint32_t& a, const create b )
{
    a = (uint32_t) ( a | (uint32_t) b ); return( a );
}

constexpr create& operator -= ( create& a, const create b )
{
    a = (create) ( (uint32_t) a & ~( (uint32_t) b ) ); return( a );
}

constexpr create& operator -= ( create& a, const uint32_t b )
{
    a = (create) ( (uint32_t) a & ~b ); return( a );
}

constexpr uint32_t& operator -= ( uint32_t& a, const create b )
{
    a = (uint32_t) ( a & ~( (uint32_t) b ) ); return( a );
}

/*
 * NOTE
 * &= keeps the bits given, -= removes them - the two are not
 * interchangeable. |= is intentionally absent, it would only
 * duplicate +=, and ^ has no meaning for these flags.
 */
constexpr create& operator &= ( create& a, const create b )
{
    a = (create) ( (uint32_t) a & (uint32_t) b ); return( a );
}

constexpr create& operator &= ( create& a, const uint32_t b )
{
    a = (create) ( (uint32_t) a & b ); return( a );
}

constexpr uint32_t& operator &= ( uint32_t& a, const create b )
{
    a = (uint32_t) ( a & (uint32_t) b ); return( a );
}

/*
 * task execution states
 *******************************************************************
 */
enum class state: int32_t
{
    READY = 0,
    ACTIVE,
    DELETED,                // must remain between ACTIVE and SUSPENDED
    SUSPENDED,
    DELAYED,
    AWAIT_SIGNALS,
    AWAIT_NOTIFICATION,
    WAIT_TASK,
    WAIT_EVENT,
    WAIT_FLAGS,
    WAIT_INTEGRAL,
    WAIT_COUNTDOWN,
    WAIT_MEMPOOL,
    SEND_QUEUE,
    RECEIVE_QUEUE,
    /*
     * states below are prioritized pending states
     */
    BLOCKED_BY_PRIORITY = UINT16_MAX,
    RETAIN_TIMER,
    RETAIN_MUTEX,
    LOCK_WRITER,
    LOCK_READER,
    PUSH_STACK,
    POP_STACK,
    SEND_MAILBOX,
    RECEIVE_MAILBOX,
    WAIT_SEMAPHORE,
    WAIT_LIST
};

/*
 * return results of microPlasma API functions
 *******************************************************************
 */
enum class result: uint32_t
{
    OK = 0,
    TIMEOUT,
    ABORT,
    RETRY,
    DELETED,
    INVALID
};

/*
 * specialized timeout values
 *******************************************************************
 */
namespace timeout
{
    constexpr uint32_t NONE     = 0;
    constexpr uint32_t INFINITE = (uint32_t) ~0;
};

/*
 * type of awaiting used for signals & flags
 *******************************************************************
 */
enum class await: uint32_t
{
    ANY = 0,
    ALL,
    ANY_RESET,
    ALL_RESET,
    RESET = ALL_RESET
};

constexpr await& operator -= ( await& a, const await b )
{
    a = (await) ( (uint32_t) a - (uint32_t) b ); return( a );
}

constexpr await& operator += ( await& a, const await b )
{
    a = (await) ( (uint32_t) a + (uint32_t) b ); return( a );
}

/*
 * notification actions
 *******************************************************************
 */
enum class action: uint32_t
{
    NONE = 0,
    CLEAR,
    DECREMENT,
    INCREMENT
};

/**
 * namespace end
 *******************************************************************************
 */
};  // namespace mT

/**
 * global constexpr / inline functions
 *******************************************************************************
 */

/*
 * (milli)seconds to ticks convertion
 *******************************************************************
 */
constexpr uint32_t mP_MS2TICKS( const uint32_t ms )
{
    return( (uint32_t) ( ( (uint64_t) ms * mP_TICKS_PER_SECOND + 999 ) / 1000 ) );
}

constexpr uint32_t mP_S2TICKS( const uint32_t s )
{
    return( mP_MS2TICKS( 1000 * s ) );
}

/*
 * rounded versions, always guarantees at least one tick
 */
constexpr uint32_t mP_RMS2TICKS( const uint32_t ms )
{
    return( mP_MS2TICKS( ms + 1 ) );
}

constexpr uint32_t mP_RS2TICKS( const uint32_t s )
{
    return( mP_RMS2TICKS( 1000 * s ) );
}

/*
 * ticks to milliseconds convertion
 *******************************************************************
 */
constexpr uint32_t mP_TICKS2MS( const uint32_t ticks )
{
    return( (uint32_t) ( ( (uint64_t) ticks * 1000 ) / mP_TICKS_PER_SECOND ) );
}

constexpr uint32_t mP_TICKS2S( const uint32_t ticks )
{
    return( mP_TICKS2MS( ticks ) / 1000 );
}

/*
 * indicates the active task has finished using the floating point context
 * which will save stack space & execution time when interrupted by an interrupt
 */
mP_INLINE
void mP_FPC_RELEASE()
{
    uint32_t priority = __get_BASEPRI();
    __set_BASEPRI_MAX( mP_NVIC_HIGHEST_PRIORITY << ( 8 - __NVIC_PRIO_BITS ) );
    //__DSB();              // only for a Cortex-M7 r0p0 or r0p1: enable both,
    //__ISB();              // see THE BARRIERS OF THE CORE in 00_mC_lock.hpp
    __set_CONTROL( __get_CONTROL() & 0x3 );
    __set_BASEPRI( priority );
#if ( mP_CORTEX_Mx == 7 )
    __DSB();
#endif
    __ISB();
}

#define mP_FPC_DONE     mP_FPC_RELEASE      // for compatibility reasons

/*
 * general array initialization without a loop
 *******************************************************************
 */
template<typename T, unsigned N, T V> struct mP_INIT_ARRAY
{
    mP_INLINE
    static void execute( T *t_p )
    {

        if constexpr ( N > 0 )
        {
            t_p[N - 1] = V;
            mP_INIT_ARRAY<T, N - 1, V>::execute( t_p );
        }

    }

};

/*
 * general array zero check without a loop
 *******************************************************
 */
template<typename T, unsigned N> struct mP_ALL_ZERO
{
    mP_INLINE
    static bool check( const T *t_p )
    {

        if constexpr ( N > 0 )
        {
            return( ( t_p[N - 1] == 0 ) && mP_ALL_ZERO<T, N - 1>::check( t_p ) );
        }
        else
        {
            return( true );
        }

    }

};

/**
 * namespace end
 *******************************************************************************
 */
};  // namespace microPlasma

/**
 * components include
 *******************************************************************************
 */
#include "__dll.hpp"
#include "__sll.hpp"
#include "00_mC_lock.hpp"
#include "01_mC_heap.hpp"
#include "01_mC_object.hpp"
#include "02_mC_allocator.hpp"
#include "02_mC_component.hpp"
#include "02_mC_task.hpp"
#include "03_mC_dynqueue.hpp"
#include "03_mC_event.hpp"
#include "03_mC_flags.hpp"
#if ( mP_SUPPORT_SELECT != 0 )
#include "03_mC_selector.hpp"      // derives from mC::flags - must follow 03_mC_flags.hpp
#endif
#include "03_mC_integral.hpp"
#include "03_mC_countdown.hpp"
#include "03_mC_list.hpp"
#include "03_mC_mailbox.hpp"
#include "03_mC_mempool.hpp"
#include "03_mC_mutex.hpp"
#include "03_mC_queue.hpp"
#include "03_mC_rdwrlock.hpp"
#include "03_mC_semaphore.hpp"
#include "03_mC_stack.hpp"
#include "04_mC_microCore.hpp"
#include "05_mP_object.hpp"
#include "06_mP_task.hpp"
#include "06_mP_timer.hpp"
#include "07_mP_dynqueue.hpp"
#include "07_mP_event.hpp"
#include "07_mP_flags.hpp"
#if ( mP_SUPPORT_SELECT != 0 )
#include "07_mP_selector.hpp"      // derives from mP::flags_t - must follow 07_mP_flags.hpp
#endif
#include "07_mP_integral.hpp"
#include "07_mP_countdown.hpp"
#include "07_mP_list.hpp"
#include "07_mP_mailbox.hpp"
#include "07_mP_mempool.hpp"
#include "07_mP_mutex.hpp"
#include "07_mP_mutexslim.hpp"
#include "07_mP_queue.hpp"
#include "07_mP_rdwrlock.hpp"
#include "07_mP_semaphore.hpp"
#include "07_mP_stack.hpp"

/**
 * namespace
 *******************************************************************************
 */
namespace microPlasma
{
/**
 * prototypes
 *******************************************************************************
 */

namespace mP
{
/**
 * interface & classes
 *******************************************************************************
 */
class kernel final: private mC::microCore
{
    public:
        using idlehook_t = std::function<void ()>;

    public:
        /*
         * the microPlasma idle hook function
         * the user may set this function to get called when the system is idle
         *
         * the hook MUST NOT block. it runs on the idle task, and any blocking
         * call suspends that task and takes it out of its ready list. as soon
         * as every other task is waiting too - which is exactly the situation
         * the idle task exists for - the scheduler finds an empty ready list
         * and has nothing left to activate.
         ***********************************************************************************
         */
        static idlehook_t IdleHook;

    public:
        kernel()
        {
        }

        /*
         * starts the scheduler: creates the idle task, enables the system tick (not in
         * tickless mode) and switches to the most urgent ready task. call it once, at
         * the end of main(). it never returns; a second call returns at once.
         *
         * nothing may wait or block before Run() - there is no scheduler yet to switch
         * to. objects and tasks may be created before it, at file scope or in main().
         */
        static void Run()
        {
            /*
             * make sure to only start the system once
             */
            if( _running )
            {
                return;
            }

            _running = true;

            /*
             * the microPlasma idle task
             * implemented as a const lambda function
             ***********************************************************************************
             * NOTE
             * the idle task is using the microCore's idle task object
             */
            _idleTask_p = new mP::task( [] ( mP::task *, void * )
            {
                /*
                 * enable the SysTick timer
                 */
            #if ( mP_TICKLESS_MODE == 0 )
                SysTick->CTRL |= SysTick_CTRL_ENABLE_Msk;
            #endif

                /*
                 * invoke the scheduler for the first time
                 */
                invokeScheduler();

                /*
                 * idle loop
                 */
                while( true )
                {
                    ++_idleCnt;

                    if( !mC::microCore::garbageCollection() )
                    {
                        /*
                         * call the idle hook if provided by the user
                         */
                        if( IdleHook )
                        {
                            IdleHook();
                        }

                    }

                }

            }, *idleTask() );

            /*
             * start the core
             */
            microCore::run();
        }

        /*
         * the ticks counted since the start; wraps around at 2^32.
         */
        /*
         * NOTE
         * the tick counter is not volatile - see mC::microCore::getTicks().
         * it is safe to read, but must not be used as the condition of a
         * lock free busy wait; use mP::task::Delay() or a timeout instead.
         */
        mP_INLINE
        static uint32_t Ticks()
        {
            return( getTicks() );
        }

        /*
         * the task that is running, as an opaque pointer - for comparison and
         * diagnostics only.
         */
        mP_INLINE
        static void *ActiveTask()
        {
            return( (void *) activeTask() );
        }

        /*
         * how many times the idle loop has run since the start or the last
         * ResetIdleCount(): a measure of the time left over. wraps around at 2^32.
         */
        mP_INLINE
        static uint32_t IdleCount()
        {
            return( _idleCnt );
        }

        /*
         * sets IdleCount() back to 0.
         */
        mP_INLINE
        static void ResetIdleCount()
        {
            _idleCnt = 0;
        }

        /*
         * collects everything the garbage collection holds back, now and in the
         * calling task, instead of waiting for the idle task. yields between the
         * blocks, so more urgent tasks keep running. returns at once when the garbage
         * collection is switched off (mP_GARBAGE_COLLECTION 0) or nothing is pending.
         */
        static void GarbageCollection()
        {
            while( microCore::garbageCollection() ) { mP::task::Yield(); }
        }

        /*
         * adds a block of memory, external RAM for instance, to the application heap:
         * the heap of microPlasma (mP_APPLICATION_HEAP 0) or the heap of the
         * application (mP_APPLICATION_HEAP n). it does nothing where new uses
         * malloc/free of the C library: with mP_APPLICATION_HEAP 1, and with
         * mP_APPLICATION_HEAP 0 when mP_HEAP_SIZE is 0. a nullptr or a size of 0 does
         * nothing either.
         * the memory must stay valid for as long as the system runs.
         */
        static void AddHeapMemory( void * const mem_p, size_t size );

        /*
         * counts one tick: resumes every task whose delay or timeout has run out -
         * timers are tasks, so this includes the timers that are due - and, with time
         * slicing, counts down the slice of the running task.
         *
         * in tickless mode (mP_TICKLESS_MODE 1) nothing else counts ticks, and the
         * application calls this function itself, from a task or the idle hook. in
         * normal mode the SysTick interrupt calls it - the application must not.
         */
        mP_INLINE
        static void ExecuteTick()
        {
            microCore::executeTick();
        }

        /*
         * starts the SysTick timer, and with it the tick of the kernel.
         */
        mP_INLINE
        static void EnableTick()
        {
            microCore::enableTick();
        }

        /*
         * stops the SysTick timer. while it stands no tick is counted: timeouts, delays
         * and timers stand still with it.
         */
        mP_INLINE
        static void DisableTick()
        {
            microCore::disableTick();
        }

    public:
        /*
         * the control block behind a handle - the kernel's own data structure.
         *
         * WARNING
         * experts only: nothing in it is part of the interface, and changing it
         * bypasses every lock of the kernel.
         */
        template<class T>
        static T *OCB( mP::object<T> *object_p )
        {
            return( object_p->OCB() );
        }

    private:
        static inline bool      _running    = false;
        static inline uint32_t  _idleCnt    = 0;
        static inline mP::task *_idleTask_p = nullptr;
};

/**
 * class inline functions/variables
 *******************************************************************************
 */
inline kernel::idlehook_t kernel::IdleHook;

/**
 * namespace end
 *******************************************************************************
 */
};  // namespace mP
};  // namespace microPlasma

/**
 * include files - level 8, on top of mP::kernel
 *******************************************************************************
 */
#if ( mP_SUPPORT_SELECT != 0 )
#include "08_mP_select.hpp"        // needs mP::kernel::Ticks() and the level 7 handles it takes from
#endif

/**
 * additional functions
 *******************************************************************************
 */
void *static_new( size_t s );
extern "C" void *renew( void *p, size_t ns );

/**
 * forced usage of namespace microPlasma
 *******************************************************************************
 */
using namespace microPlasma;

#endif

