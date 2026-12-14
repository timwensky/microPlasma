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
 * microPlasma LEVEL 2: mC::task
 *
 ******************************************************************************/
#ifndef __mC_task_HPP__
#define __mC_task_HPP__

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
 * forward declarations
 *******************************************************************************
 */
namespace mP
{
    class task;
    class timer;
};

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

#if ( mP_SUPPORT_TASK_STORAGE != 0 )
/*
 * task local storage entry
 * the type specific part is derived from this in mP::task::storage<T>
 */
struct storage_t: public dll::node<storage_t>
{
    const void *type_p;                     // identity of the stored type
    uint32_t    referenceCnt;
    void      (*dispose_p)( void * );       // destructs the payload & frees the entry
};
#endif

/*
 * what a task needs to wait with a timeout: its place in the timer list of the
 * kernel and the tick it is due. only tasks wait there - a timer is a task -
 * so no other control block carries these 16 bytes.
 * the tag timed makes this a second place in a list of tasks, beside the one
 * of dll::node<task> in the ready and wait lists. so the timer list holds task
 * pointers as well, and no access to it needs a pointer adjustment
 */
class timed: public dll::node<task, timed>
{
    public:
        using list_t = dll::list<task, timed>;      // the timer list

    public:
        uint32_t timeout;

    public:
        timed(): timeout( 0 )
        {
        }

        /*
         * leaves the timer list, if the task is in it
         *
         * NOTE
         * defined behind class task: Remove() casts its node to task *, and
         * only where task is complete does that cast adjust the pointer
         */
        mP_INLINE
        void remove();

};

/*
 * core task class
 */
class task final: public dll::node<task>, public timed, public object
{
    public:
        using worker_t = std::function<void ( mP::task *, void * )>;
        using timer_t  = std::function<void ()>;

    public:
        uint32_t          id;

        union
        {
        worker_t          worker;             // a task's worker function
        timer_t           timer;              // a timer's worker function
        };

        object           *blocker_p;          // the object blocking this task, because it is owned by another task

        mT::state         state;
        mT::result        result;

        uint32_t          actualPriority;
        uint32_t          masterPriority;
        uint32_t          resumePriority;

        union                               // anonymous union for tasks & timers
        {
        uint32_t          signals;          // for tasks
        task             *possessor_p;      // for timers
        };

        union                               // anonymous union for tasks & timers
        {
        uint32_t          notificationCnt;  // for tasks
        uint32_t          timerPeriod;      // for timers
        };

        uint32_t         *stackMemory_p;
        uint32_t         *stackPointer_p;

        union
        {
        bool              aborted;          // task is aborted
        bool              stopped;          // timer is stopped
        };

    #if ( mP_SUPPORT_TASK_ABORT != 0 )
        bool              confirm;          // abortion must be confirmed (tasks only)
    #endif

    #if ( mP_SUPPORT_TASK_MONITOR != 0 )
        bool              monitored;        // the task is monitored, see mP::task::Monitor()
        bool              alive;            // equal to _round once the task has reported in this round
    #endif

        /*
         * Missing() reports on top of the monitor only: without
         * mP_SUPPORT_TASK_MONITOR there is no round a task could be missing in.
         * the preprocessor tests the two switches, so a configuration that
         * does not know them compiles unchanged: there both count as 0
         */
    #if ( mP_SUPPORT_TASK_MONITOR == 0 ) && ( mP_ENABLE_MONITOR_ANALYSIS != 0 )
        static_assert( false,
                       "mP_ENABLE_MONITOR_ANALYSIS requires mP_SUPPORT_TASK_MONITOR: without the monitor there is no round a task could be missing in" );
    #endif

        dll::list<task>   waitingList;      // tasks waiting for this task to finish
                                            // or pending list for timer synchronization primitive

    #if ( mP_SUPPORT_TASK_STORAGE != 0 )
        dll::list<storage_t> storageList;   // local task's storage, one entry per stored type
    #endif

    #if ( mP_SUPPORT_TASK_NAME != 0 )
        alignas( 4 ) char name[mP_SUPPORT_TASK_NAME + 1];    // 4 byte aligned: mP_SCHEDULER_ANALYSIS traces *(uint32_t *) name
    #endif

    public:
        task( uint32_t option ): object( option ),
                                 blocker_p      ( nullptr ),
                                 state          ( mT::state::DELETED ),
                                 result         ( mT::result::OK ),
                                 actualPriority ( 0 ),
                                 masterPriority ( 0 ),
                                 resumePriority ( 0 ),
                                 signals        ( 0 ),
                                 notificationCnt( 0 ),
                                 stackMemory_p  ( nullptr ),
                                 aborted        ( false )
                             #if ( mP_SUPPORT_TASK_ABORT != 0 )
                                ,confirm        ( false )
                             #endif
                             #if ( mP_SUPPORT_TASK_MONITOR != 0 )
                                ,monitored      ( false )
                                ,alive          ( false )
                             #endif
                             #if ( mP_SUPPORT_TASK_NAME != 0 )
                                ,name           { 0 }
                             #endif
        {
            id = ++_id;

            if( ( option & create::timer ) == 0 )
            {
                new( &worker ) worker_t();
            }
            else
            {
                new( &timer ) timer_t();
            }

        }

        ~task()
        {

            if( stackMemory_p != nullptr )
            {
                mC::heap::memfree( stackMemory_p );
            }

            if( ( object::create & create::timer ) == 0 )
            {
                worker.~worker_t();
            }
            else
            {
                timer.~timer_t();
            }

        }

        void dispose() override
        {
            bool cleanup;

            /*
             * NOTE
             * stackMemory_p intentionally not reset
             */
            if( cleanup = ( ( object::create & mT::create::TASK_LAUNCH ) == 0 ); cleanup )
            {

                if( ( object::create & create::timer ) == 0 )
                {
                    worker = nullptr;
                }
                else
                {
                    timer  = nullptr;
                }

                resumePriority =
                actualPriority =
                masterPriority = 0;
            }
            else
            {

                if( ( object::create & mT::create::TASK_RUN_ONCE ) != 0 )
                {
                    worker = nullptr;
                }

                resumePriority =
                actualPriority = masterPriority;
            }

            blocker_p       = nullptr;
            state           = mT::state::DELETED;
            result          = mT::result::OK;
            timeout         =
            signals         =
            notificationCnt = 0;
            aborted         = false;
        #if ( mP_SUPPORT_TASK_ABORT != 0 )
            confirm         = false;
        #endif

            waitingList.Purge();

        #if ( mP_SUPPORT_TASK_STORAGE != 0 )
            for( storage_t *storage_p = storageList.GetHead(); storage_p != nullptr; storage_p = storageList.GetHead() )
            {
                storage_p->Remove(); storage_p->dispose_p( storage_p );
            }
        #endif

        #if ( mP_SUPPORT_TASK_MONITOR != 0 )
            /*
             * every end of a task passes here and ends its monitoring.
             * a task with TASK_LAUNCH switches it on again once relaunched
             */
            monitor( false );
        #endif

            /*
             * dispose underlying object & unregister IRQn if demanded
             */
            object::dispose( cleanup );
        }

        mP_INLINE
        void createStack( size_t size )
        {
            uint32_t byteSize = size * sizeof( uint32_t );
    #if ( mP_ENABLE_STACK_ANALYSIS != 0 )
            uint32_t *previous_p = stackMemory_p;
    #endif

            /*
             * allocate stack memory
             */
            if( stackMemory_p == nullptr )
            {

                if( ( create & mT::create::SHORT_LIVED ) == 0 )
                {
                    stackMemory_p = (uint32_t *) mC::heap::staticalloc( byteSize );
                }
                else
                {
                    stackMemory_p = (uint32_t *) mC::heap::memalloc( byteSize );
                }

            }
            else if( mC::heap::memsize( stackMemory_p ) < byteSize )
            {
                mC::heap::memfree( stackMemory_p );

                if( ( create & mT::create::SHORT_LIVED ) == 0 )
                {
                    stackMemory_p = (uint32_t *) mC::heap::staticalloc( byteSize );
                }
                else
                {
                    stackMemory_p = (uint32_t *) mC::heap::memalloc( byteSize );
                }

            }

    #if ( mP_ENABLE_STACK_ANALYSIS != 0 )
            /*
             * fill the stack with dummy values (needed for stack usage analysis)
             *
             * NOTE
             * this happens ONCE per stack BLOCK, not on every initStack(). a
             * timer rebuilds its frame on every Start() and a relaunched task
             * keeps its stack, while the watermark is meant to span ALL of
             * those runs - refilling would reset it every time
             */
            if( ( stackMemory_p != nullptr ) && ( stackMemory_p != previous_p ) )
            {
                uint32_t *stack_p = stackMemory_p;

                for( uint32_t *end_p = &stack_p[mC::heap::memsize( stack_p ) / sizeof( uint32_t )]; stack_p != end_p; ++stack_p )
                {
                    *stack_p = 0xdeadbeef;
                }

            }
    #endif
        }

        mP_INLINE
        void initStack( uint32_t thisObj, uint32_t entry, uint32_t arg )
        {
            uint32_t  *stack_p = stackMemory_p;
            uint32_t   size    = mC::heap::memsize( stack_p ) / sizeof( uint32_t );

            /*
             * NOTE
             * the analysis fill lives in createStack(), once per stack block
             */

            /*
             * the top 8 byte aligned, as the AAPCS wants the stack at every
             * call: a block of the heap is only aligned to mP_HEAP_ALIGNMENT,
             * at 4 its end can lie 4 bytes off. a variadic function would then
             * read a double or a 64 bit value from the wrong registers
             */
            stack_p = (uint32_t *) ( (uint32_t) &stack_p[size] & ~7u );

            *( --stack_p ) = (uint32_t) 0x01000000;                                 // xPSR
            *( --stack_p ) = (uint32_t) entry;                                      // entry function
            *( --stack_p ) = (uint32_t) 0xfffffffe;                                 // lr (will cause fault exception if ever used)

            /*
             ( --stack_p ) = (uint32_t) 0x12;                                       // r12
             ( --stack_p ) = (uint32_t) 0x03;                                       // r3
             ( --stack_p ) = (uint32_t) 0x02;                                       // r2
            */
                 stack_p  -= 4;                                                     // optimization

            *(   stack_p ) = (uint32_t) arg;                                        // r1 -> second argument
            *( --stack_p ) = (uint32_t) thisObj;                                    // r0 -> first argument (this)
            *( --stack_p ) = (uint32_t) 0xfffffffd;                                 // lr, task uses PSP, task does not use floating point unit (for CM4)

            /*
             ( --stack_p ) = (uint32_t) 0x11;                                       // r11
             ( --stack_p ) = (uint32_t) 0x10;                                       // r10
             ( --stack_p ) = (uint32_t) 0x09;                                       // r9
             ( --stack_p ) = (uint32_t) 0x08;                                       // r8
             ( --stack_p ) = (uint32_t) 0x07;                                       // r7
             ( --stack_p ) = (uint32_t) 0x06;                                       // r6
             ( --stack_p ) = (uint32_t) 0x05;                                       // r5
             ( --stack_p ) = (uint32_t) 0x04;                                       // r4
            */

                 stack_p  -= 8;                                                     // optimization

            /*
             * save current stack pointer
             */
            stackPointer_p = stack_p;
        }

        mP_INLINE
        void remove()
        {
            dll::node<task>::Remove();
        }

        mP_INLINE
        dll::list<task> *list()
        {
            return( dll::node<task>::List() );
        }

    #if ( mP_SUPPORT_TASK_MONITOR != 0 )
        /*
         * NOTE
         * the monitor is only touched by tasks, never by an ISR: the scheduler
         * lock (minimum) is enough. dispose() holds one already
         */
        mP_INLINE
        void monitor( bool on )
        {

            if( on == monitored )
            {
                return;
            }

            if( monitored = on; on )
            {
                alive = !_round;            // not reported yet in this round
                ++_monitorCount;
            }
            else
            {

                if( alive == _round )
                {
                    --_aliveCount;
                }

                --_monitorCount;
            }

        }

        mP_INLINE
        void report()
        {

            if( ( monitored ) && ( alive != _round ) )
            {
                alive = _round;
                ++_aliveCount;
            }

        }

        mP_INLINE
        static bool allReported()
        {

            if( _aliveCount != _monitorCount )
            {
                return( false );
            }

            _round      = !_round;          // every monitored task counts as not reported again
            _aliveCount = 0;

            return( true );
        }

        mP_INLINE
        bool missing() const
        {
            return( ( monitored ) && ( alive != _round ) );
        }
    #endif

    private:
        inline static uint32_t _id = 0;

    #if ( mP_SUPPORT_TASK_MONITOR != 0 )
        inline static uint32_t _monitorCount = 0;       // the monitored tasks
        inline static uint32_t _aliveCount   = 0;       // the monitored tasks that have reported in this round
        inline static bool     _round        = false;   // flips with every complete round
    #endif
};

/**
 * class inline functions
 *******************************************************************************
 */
mP_INLINE
void timed::remove()
{
    dll::node<task, timed>::Remove();
}

/**
 * namespace end
 *******************************************************************************
 */
};  // namespace mC
};  // namespace microPlasma

#endif

