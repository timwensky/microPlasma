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
 * microPlasma LEVEL 7: mP::list
 *
 ******************************************************************************/
#ifndef __mP_list_HPP__
#define __mP_list_HPP__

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
namespace sll
{
using node = ::sll::link;

/*
 * a singly linked list of nodes that tasks can wait on. the nodes belong to
 * the application: T derives from mP::sll::node, the list links them in
 * without a copy and never frees one. a node is in one list at a time.
 */
template<class T>
class list final: public object<mC::list<::sll::list<>>>
{
    private:
        using Self = list;
        using Core = mC::list<::sll::list<>>;

    public:
        /*
         * creates an empty list.
         */
        list( mT::create create = mT::create::NONE ): object<Core>( create )
        {
        }

        ~list()
        {
            object<Core>::release();
        }

        list( const list& other ): object<Core>( other )
        {
        }

        list( list&& other ): list( other )
        {
        }

        /*
         * copy-and-swap idiom for handle assignment
         */
        mP_COPY_SWAP( Self, Core )

        /*
         * sets the list up anew: Dispose() - waiting tasks get DELETED, the nodes are
         * dropped.
         */
        void operator () ()
        {
            LockScheduler()
            {
                /*
                 * delete the list
                 */
                Dispose();
            }
            UnlockScheduler();
        }

        /*
         * links the node in at the head and resumes the waiting tasks.
         */
        void AddHead( T *node_p )
        {
            Core *lcb_p = this->_ocb_p;

            uint32_t handle = lcb_p->enterCriticalSection();
            {
                lcb_p->content.AddHead( node_p );

                /*
                 * wake every waiter: GetHead() and GetTail() do NOT consume
                 * the element, so a single added element can satisfy more
                 * than one waiter. pendingList is therefore a plain FIFO
                 * (pendingDelay, O(1)) and the scheduler arbitrates by
                 * priority - same pattern as mP::queue. RemoveHead() waiters
                 * that lose the race re-suspend with their remaining timeout.
                 */
                if( mC::microCore::resumeTasklist( *lcb_p, mT::result::RETRY ) )
                {
                    mC::microCore::invokeScheduler();
                }

            }
            lcb_p->leaveCriticalSection( handle );
        }

        /*
         * as AddHead( node_p ).
         */
        mP_INLINE
        void AddHeadFromISR( T *node_p )
        {
            AddHead( node_p );
        }

        /*
         * links the node in at the tail and resumes the waiting tasks.
         */
        void AddTail( T *node_p )
        {
            Core *lcb_p = this->_ocb_p;

            uint32_t handle = lcb_p->enterCriticalSection();
            {
                lcb_p->content.AddTail( node_p );

                /*
                 * wake every waiter: GetHead() and GetTail() do NOT consume
                 * the element, so a single added element can satisfy more
                 * than one waiter. pendingList is therefore a plain FIFO
                 * (pendingDelay, O(1)) and the scheduler arbitrates by
                 * priority - same pattern as mP::queue. RemoveHead() waiters
                 * that lose the race re-suspend with their remaining timeout.
                 */
                if( mC::microCore::resumeTasklist( *lcb_p, mT::result::RETRY ) )
                {
                    mC::microCore::invokeScheduler();
                }

            }
            lcb_p->leaveCriticalSection( handle );
        }

        /*
         * as AddTail( node_p ).
         */
        mP_INLINE
        void AddTailFromISR( T *node_p )
        {
            AddTail( node_p );
        }

        /*
         * waits until the list holds a node and takes the head node out; returns at
         * once if there is one.
         *   the node   OK
         *   nullptr    nothing came within timeout ticks (with timeout NONE: the list
         *              is empty), the waiting task was aborted, or the list was
         *              disposed or set up anew while the task waited
         */
        T *RemoveHead( uint32_t timeout = mT::timeout::INFINITE )
        {
            mC::task *activeTask_p = mC::microCore::activeTask();
            uint32_t  begin        = mC::microCore::getTicks();
            Core     *lcb_p        = this->_ocb_p;
            T        *obj_p;

            do
            {

                uint32_t handle = lcb_p->enterCriticalSection();
                {

                    if( obj_p = (T *) lcb_p->content.RemoveHead(); obj_p != nullptr )
                    {
                        activeTask_p->result = mT::result::OK;
                    }
                    else
                    {
                        uint32_t total = ( timeout != mT::timeout::INFINITE ) ? mC::microCore::getTicks() - begin : 0;

                        if( timeout > total )
                        {
                            /*
                             * wait for memory to become available
                             */
                            object<Core>::pendingDelay( lcb_p->pendingList, activeTask_p, timeout - total, mT::state::WAIT_LIST );
                        }
                        else
                        {
                            /*
                             * waiting not successful
                             */
                            activeTask_p->result = mT::result::TIMEOUT;
                        }

                    }

                }
                lcb_p->leaveCriticalSection( handle );

            }
            while( activeTask_p->result == mT::result::RETRY );

            return( obj_p );
        }

        /*
         * as RemoveHead( NONE ): the head node, or nullptr when the list is empty.
         */
        T *RemoveHeadFromISR()
        {
            Core *lcb_p = this->_ocb_p;
            T       *obj_p;

            uint32_t handle = lcb_p->enterCriticalSection();
            {
                obj_p = (T *) lcb_p->content.RemoveHead();
            }
            lcb_p->leaveCriticalSection( handle );

            return( obj_p );
        }

        /*
         * as RemoveHead( timeout ), but the node stays in the list.
         */
        T *GetHead( uint32_t timeout = mT::timeout::INFINITE )
        {
            mC::task *activeTask_p = mC::microCore::activeTask();
            uint32_t  begin        = mC::microCore::getTicks();
            Core     *lcb_p        = this->_ocb_p;
            T        *obj_p;

            do
            {

                uint32_t handle = lcb_p->enterCriticalSection();
                {

                    if( obj_p = (T *) lcb_p->content.GetHead(); obj_p != nullptr )
                    {
                        activeTask_p->result = mT::result::OK;
                    }
                    else
                    {
                        uint32_t total = ( timeout != mT::timeout::INFINITE ) ? mC::microCore::getTicks() - begin : 0;

                        if( timeout > total )
                        {
                            /*
                             * wait for memory to become available
                             */
                            object<Core>::pendingDelay( lcb_p->pendingList, activeTask_p, timeout - total, mT::state::WAIT_LIST );
                        }
                        else
                        {
                            /*
                             * waiting not successful
                             */
                            activeTask_p->result = mT::result::TIMEOUT;
                        }

                    }

                }
                lcb_p->leaveCriticalSection( handle );

            }
            while( activeTask_p->result == mT::result::RETRY );

            return( obj_p );
        }

        /*
         * the head node, left in the list; nullptr when the list is empty.
         */
        T *GetHeadFromISR()
        {
            Core *lcb_p = this->_ocb_p;
            T    *obj_p;

            uint32_t handle = lcb_p->enterCriticalSection();
            {
                obj_p = (T *) lcb_p->content.GetHead();
            }
            lcb_p->leaveCriticalSection( handle );

            return( obj_p );
        }

        /*
         * as GetHead( timeout ), for the tail node.
         */
        T *GetTail( uint32_t timeout = mT::timeout::INFINITE )
        {
            mC::task *activeTask_p = mC::microCore::activeTask();
            uint32_t  begin        = mC::microCore::getTicks();
            Core     *lcb_p        = this->_ocb_p;
            T        *obj_p;

            do
            {

                uint32_t handle = lcb_p->enterCriticalSection();
                {

                    if( obj_p = (T *) lcb_p->content.GetTail(); obj_p != nullptr )
                    {
                        activeTask_p->result = mT::result::OK;
                    }
                    else
                    {
                        uint32_t total = ( timeout != mT::timeout::INFINITE ) ? mC::microCore::getTicks() - begin : 0;

                        if( timeout > total )
                        {
                            /*
                             * wait for tail to become available
                             */
                            object<Core>::pendingDelay( lcb_p->pendingList, activeTask_p, timeout - total, mT::state::WAIT_LIST );
                        }
                        else
                        {
                            /*
                             * waiting not successful
                             */
                            activeTask_p->result = mT::result::TIMEOUT;
                        }

                    }

                }
                lcb_p->leaveCriticalSection( handle );

            }
            while( activeTask_p->result == mT::result::RETRY );

            return( obj_p );
        }

        /*
         * the tail node, left in the list; nullptr when the list is empty.
         */
        T *GetTailFromISR()
        {
            Core *lcb_p = this->_ocb_p;
            T       *obj_p;

            uint32_t handle = lcb_p->enterCriticalSection();
            {
                obj_p = (T *) lcb_p->content.GetTail();
            }
            lcb_p->leaveCriticalSection( handle );

            return( obj_p );
        }

        /*
         * the node after node_p, nullptr at the end; does not wait. walking the list
         * is only safe while no other task or interrupt takes nodes out.
         */
        T *GetNext( T *node_p )
        {
            Core *lcb_p = this->_ocb_p;
            T       *obj_p;

            uint32_t handle = lcb_p->enterCriticalSection();
            {
                obj_p = (T *) lcb_p->content.GetNext( node_p );
            }
            lcb_p->leaveCriticalSection( handle );

            return( obj_p );
        }

        /*
         * as GetNext( node_p ).
         */
        mP_INLINE
        T *GetNextFromISR( T *node_p )
        {
            return( GetNext( node_p ) );
        }

        /*
         * empties the list at once and returns the former head; the nodes stay
         * chained, so the caller can walk them with their own links.
         */
        T *Purge()
        {
            Core *lcb_p = this->_ocb_p;
            T       *obj_p;

            uint32_t handle = lcb_p->enterCriticalSection();
            {
                obj_p = (T *) lcb_p->content.Purge();
            }
            lcb_p->leaveCriticalSection( handle );

            return( obj_p );
        }

        /*
         * as Purge().
         */
        mP_INLINE
        T *PurgeFromISR()
        {
            return( Purge() );
        }

        /*
         * true when the list holds no node.
         */
        bool IsEmpty() const
        {
            return( (this->_ocb_p)->content.IsEmpty() );
        }

    public:
        /*
         * as Dispose( this ).
         */
        void Dispose()
        {
            Dispose( this );
        }

    public:
        /*
         * resumes every waiting task with DELETED and drops all nodes, without
         * touching them. the handles stay valid; the list can be used again.
         */
        static void Dispose( Self *list_p )
        {
            Core *lcb_p = list_p->_ocb_p;

            uint32_t handle = lcb_p->enterCriticalSection();
            {
                /*
                 * release all pending tasks
                 */
                if( resumeTasklist( *lcb_p, mT::result::DELETED ) )
                {
                    invokeScheduler();
                }

                /*
                 * re-initialize control block
                 */
                lcb_p->dispose();
            }
            lcb_p->leaveCriticalSection( handle );

        }

        /*
         * as Dispose( &aList ).
         */
        static void Dispose( Self& aList )
        {
            Dispose( &aList);
        }

};

};  // namespace sll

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

