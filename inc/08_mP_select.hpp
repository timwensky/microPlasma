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
 * microPlasma LEVEL 8: mP::select
 *
 * waiting on several objects of different kind and content type at once, on
 * top of mP::selector (level 7) and the handles it takes from. two shapes:
 *
 *   mT::result select( selector, &which, timeout,
 *                      on( queue,   []( int& v )  { ... } ),
 *                      on( mailbox, []( Foo& f )  { ... } ),
 *                      on( stack,   []( char& c ) { ... } ) );
 *
 * every branch pairs a handle with a lambda; the branch that is ready takes
 * its item with timeout 0 and calls the lambda - waiting and taking are one
 * step. and, without taking:
 *
 *   mT::result WaitForMultiple( selector, &which, timeout, queue, mailbox, ... );
 *
 * which then only says which handle is ready; the caller receives himself.
 *
 * the result is what a directly waiting task would see: OK with the branch in
 * *which_p, TIMEOUT, ABORT (the aborted branch, -1 if the selector itself was
 * aborted) or DELETED (the disposed branch). the content type never travels:
 * it lives in the branch the caller wrote, resolved at compile time.
 *
 * every handle must be attached to THIS selector before (mP::selector::Attach);
 * one attached elsewhere counts as not attached: INVALID, its index in *which_p.
 *
 * the bits of the selector say where to look: while an attached source holds
 * an item, its bit is set, and select clears it only when it finds the
 * source empty, under the source's lock. so on a selector that select or
 * WaitForMultiple waits on, the application does not clear the bits of those
 * sources itself - no Reset(), Modify(), SetReset(), =, -= or their FromISR
 * forms on those bits, and no engine of its own on the same selector.
 *
 * level 8 because it sits above mP::kernel (it needs kernel::Ticks() for the
 * timeout bookkeeping) and above every level 7 handle it can take from -
 * microPlasma.hpp includes it after the kernel class. this is the select the
 * kernel ships; an own one gets the same footing from mP::selector::Watch(),
 * on a selector of its own
 *
 ******************************************************************************/
#ifndef __mP_select_HPP__
#define __mP_select_HPP__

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

/*
 * what select() sees of a branch: its source, the selector's watch there
 * (bit and wake result) once runSelect() has found it, and two thunks that
 * know the real types
 */
struct branch_t
{
    mC::component *source_p;                    // the branch's source
    mC::watch     *watch_p;                     // this selector's entry there - found by runSelect()
    bool         (*take)( void *self_p, mP::selector& s, branch_t& b );     // ready? then take and call - true if taken
    bool         (*holds)( void *self_p );      // does the source hold an item?
    void          *self_p;
    uint32_t       aborts;                      // the entry's count when this select began - set by runSelect()

    /*
     * the source was found empty: its bit goes, under the source's lock - no
     * item can come in between, and every later one sets the bit again. out
     * of line: one copy for all branches. the branch holds a handle of the
     * source, so its control block lives, disposed or not
     */
    mP_NOINLINE
    void drain( mP::selector& s )
    {
        uint32_t cs = source_p->enterCriticalSection();
        {

            if( !holds( self_p ) )
            {
                s.Reset( watch_p->bit );
            }

        }
        source_p->leaveCriticalSection( cs );
    }

};

/*
 * the first parameter type of a callable - the item type of a branch's lambda.
 * since C++17 noexcept is part of the type, so both flavours are listed; the
 * item is the plain value type, whatever the lambda takes it as
 */
template<class F> struct arg1: arg1<decltype( &F::operator() )> { };
template<class C, class R, class A> struct arg1<R ( C::* )( A )>                { using type = A; };
template<class C, class R, class A> struct arg1<R ( C::* )( A ) const>          { using type = A; };
template<class C, class R, class A> struct arg1<R ( C::* )( A ) noexcept>       { using type = A; };
template<class C, class R, class A> struct arg1<R ( C::* )( A ) const noexcept> { using type = A; };
template<class F> using arg1_t = typename std::remove_cv<typename std::remove_reference<typename arg1<F>::type>::type>::type;

/*
 * taking with timeout 0, per kind of handle. a kind not listed here does not
 * compile - that is the whole check
 */
template<class T, class A>
bool takeFrom( mP::queue<T, A>& h, T& item )                { return( h.Receive( item, mT::timeout::NONE ) == mT::result::OK ); }

template<class T, class A>
bool takeFrom( mP::mailbox<T, A>& h, T& item )              { return( h.Receive( item, mT::timeout::NONE ) == mT::result::OK ); }

template<class T, size_t C, size_t M, class A>
bool takeFrom( mP::dynqueue<T, C, M, A>& h, T& item )       { return( h.Receive( item, mT::timeout::NONE ) == mT::result::OK ); }

template<class T, class A>
bool takeFrom( mP::stack<T, A>& h, T& item )                { return( h.Pop( item, mT::timeout::NONE ) == mT::result::OK ); }

/*
 * a branch: handle and lambda by reference - they live in the caller's frame
 * for exactly as long as the select does. the thunk is instantiated per
 * (handle type, lambda type) and is the only place the item type appears
 */
template<class H, class F>
struct branch
{
    H& handle;
    F& fn;

    static bool take( void *self_p, mP::selector& s, branch_t& b )
    {
        branch *br = (branch *) self_p;

        /*
         * a look without a lock first: a bit that is a false alarm costs one
         * read here and the drain() of runSelect(), and no item is made and
         * destroyed
         */
        if( br->handle.IsEmpty() )
        {
            return( false );
        }

        arg1_t<F> item {};                  // value-initialised: Receive() leaves it alone on failure

        if( takeFrom( br->handle, item ) )
        {

            if( br->handle.IsEmpty() )
            {
                b.drain( s );               // the last one: the bit goes before the lambda runs
            }

            br->fn( item );
            return( true );
        }

        return( false );
    }

    static bool holds( void *self_p )
    {
        return( !( (branch *) self_p )->handle.IsEmpty() );
    }

    branch_t plain()
    {
        return( branch_t { handle.OCB(), nullptr, &take, &holds, this, 0 } );
    }

};

/*
 * a probe-only branch for WaitForMultiple(): ready means "not empty"
 */
template<class H>
struct probe
{
    H& handle;

    static bool take( void *self_p, mP::selector&, branch_t& )
    {
        return( holds( self_p ) );          // the item stays for the caller, and so does its bit
    }

    static bool holds( void *self_p )
    {
        return( !( (probe *) self_p )->handle.IsEmpty() );
    }

    branch_t plain()
    {
        return( branch_t { handle.OCB(), nullptr, &take, &holds, this, 0 } );
    }

};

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

/*
 * a branch for select(): the handle - queue, mailbox, dynqueue or stack - and
 * the lambda that gets its item. the lambda takes the item type of the
 * handle, by value or by reference. both are referenced, not copied.
 */
/**
 * global inline functions
 *******************************************************************************
 */
template<class H, class F>
branch<H, typename std::remove_reference<F>::type> on( H& handle, F&& fn )     // a named lambda comes as L&: the branch wants L
{
    return( branch<H, typename std::remove_reference<F>::type> { handle, fn } );
}

/*
 * the engine. rules:
 *   - while an attached source holds an item, its bit is set: the kick sets
 *     it, Attach() sets it once, and only a select that finds the source
 *     empty clears it, under the source's lock. so only the branches whose
 *     bits are set are looked at, and every own bit is waited on
 *   - events before values, each in argument order: DELETED is a state and
 *     reported as soon as seen; ABORT of a source is counted at its entry, and
 *     a count that changed since this select began is an abort of that branch
 *     - one from before is not ours, like a direct waiter that was not there
 *     yet. the branches are gone through for events only when the selector's
 *     count of them changed, before the values and once more before waiting.
 *     a value that has to wait for the next select stays in its source
 *   - ABORT out of Wait() is told apart by the selector's counts: its own
 *     Abort() (-1), an event at some source (look again), or neither - this
 *     task was resumed or aborted (-1, as with every wait)
 */
inline mT::result runSelect( mP::selector& s, int32_t *which_p, uint32_t timeout, branch_t branches[], int32_t n )
{
    mC::selector *scb_p  = s.OCB();
    mT::result    result = mT::result::INVALID;
    uint32_t      begin  = mP::kernel::Ticks();
    uint32_t      mask   = 0;
    uint32_t      aborts = scb_p->aborts;
    uint32_t      events = scb_p->events;       // read before the entries' counts: what comes after is seen
    int32_t       which  = -1;

    /*
     * the entries, under one scheduler lock instead of one source lock each:
     * chains and entries change in tasks only - Attach, Detach, Dispose - and
     * a kick in an ISR only reads them
     */
    LockScheduler()
    {

        for( int32_t i = 0; ( i < n ) && ( which < 0 ); ++i )
        {
            mC::watch *w = mC::selector::find( *branches[i].source_p, scb_p );

            if( w == nullptr )
            {
                which = i;                      // not attached to this selector
            }
            else
            {
                branches[i].watch_p = w;
                branches[i].aborts  = w->aborts;
                mask               |= w->bit;
            }

        }

    }
    UnlockScheduler();

    if( which >= 0 )
    {
        *which_p = which;
        return( result );                       // INVALID - a contract violation, not a wait
    }

    do
    {
        /*
         * events first. an ABORT or DELETED at any source of the selector
         * counts events up; only then every branch, DELETED before ABORT, each
         * in argument order - a bit cannot carry an event to several waiters
         */
        if( events != scb_p->events )
        {
            events = scb_p->events;

            for( int32_t i = 0; ( i < n ) && ( which < 0 ); ++i )
            {

                if( branches[i].watch_p->result == mT::result::DELETED )
                {
                    which  = i;
                    result = mT::result::DELETED;   // a state
                }

            }

            for( int32_t i = 0; ( i < n ) && ( which < 0 ); ++i )
            {

                if( branches[i].watch_p->aborts != branches[i].aborts )
                {
                    which  = i;
                    result = mT::result::ABORT;     // an event since this select began
                }

            }

        }

        /*
         * values: only where the bit is set, in argument order. a source found
         * empty gives its bit up, under its own lock
         */
        uint32_t pending = s.Get() & mask;

        for( int32_t i = 0; ( i < n ) && ( which < 0 ) && ( pending != 0 ); ++i )
        {

            if( ( pending & branches[i].watch_p->bit ) != 0 )
            {

                if( branches[i].take( branches[i].self_p, s, branches[i] ) )
                {
                    which  = i;
                    result = mT::result::OK;
                }
                else
                {
                    branches[i].drain( s );
                }

            }

        }

        /*
         * a drain may have taken the bit an ABORT or DELETED had just set:
         * the count once more before waiting. on ABORT out of Wait() with
         * events changed, the top of the next round takes the count over
         */
        if( ( which < 0 ) && ( events == scb_p->events ) )
        {
            uint32_t total = ( timeout != mT::timeout::INFINITE ) ? mP::kernel::Ticks() - begin : 0;
            uint32_t bits;

            if( timeout > total )
            {
                result = s.Wait( mask, mT::await::ANY, &bits, timeout - total );

                if( result == mT::result::ABORT )
                {

                    if( scb_p->aborts != aborts )
                    {
                        break;                      // the selector itself: -1
                    }

                    if( scb_p->events != events )
                    {
                        continue;                   // a source: look again
                    }

                    break;                          // neither: this task was resumed or aborted, -1
                }

                if( result != mT::result::OK )
                {
                    break;                          // TIMEOUT, or DELETED of the selector itself: -1
                }

            }
            else
            {
                result = mT::result::TIMEOUT;
                break;
            }

        }

    }
    while( which < 0 );

    *which_p = which;

    return( result );
}

/*
 * waits until one of the branches is ready and takes its item - waiting and
 * taking are one step - then calls the lambda of that branch with it, in the
 * calling task. one branch per call; returns at once if one is ready.
 * events come before values, each in argument order.
 *   OK       *which_p is the branch whose lambda ran
 *   TIMEOUT  none was ready within timeout ticks; with timeout NONE at once.
 *            *which_p is -1
 *   ABORT    a source was aborted since the call began: *which_p is its
 *            branch. Abort() on the selector, or the waiting task was
 *            aborted: -1
 *   DELETED  a source was disposed: *which_p is its branch. the selector was
 *            disposed: -1
 *   INVALID  a handle is not attached to s: *which_p is its branch; nothing
 *            was waited for
 */
template<class... B>
mT::result select( mP::selector& s, int32_t *which_p, uint32_t timeout, B... branches )
{
    branch_t plain[] = { branches.plain()... };

    return( runSelect( s, which_p, timeout, plain, (int32_t) ( sizeof...( B ) ) ) );
}

/*
 * as select(), but takes nothing: OK says which handle holds an item. the
 * caller then takes it itself, with timeout NONE - another task may have been
 * quicker.
 */
template<class... H>
mT::result WaitForMultiple( mP::selector& s, int32_t *which_p, uint32_t timeout, H&... handles )
{
    return( select( s, which_p, timeout, probe<H> { handles }... ) );     // the probes live as select()'s parameters
}

/**
 * interface & classes
 *******************************************************************************
 */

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
