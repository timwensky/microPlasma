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
 * mP::select - examples
 *
 * this file compiles as one unit against microPlasma with
 * mP_SUPPORT_SELECT == 1 (the last example needs 2; with 0 there is no
 * selector). every example is complete in itself; the application functions
 * it calls are declared below and left to the reader.
 *
 * examples 1 to 5 differ in WHERE the selector lives - the one decision
 * select asks of you. 6 and 7 show the two levels below select: which one is
 * ready, and the raw bits. 8 is the second mode of the switch.
 *
 *   1. local in the task body       the common case, SHORT_LIVED by default
 *   2. per call, inside a helper    comes and goes with every call
 *   3. member of a class            as long-lived as its owner: create::NONE
 *   4. one selector, several tasks  the same handle, each task its own branches
 *   5. static, fed from an ISR      register the interrupt first, then attach
 *   6. WaitForMultiple              which one is ready - then receive yourself
 *   7. an engine of your own        Attach() gives the bit, Watch() the entry
 *   8. two selectors, one source    only with mP_SUPPORT_SELECT == 2
 *
 * the result of select is what a task waiting on the source directly would
 * get: OK with the branch in 'which' - its position in the argument list,
 * counted from 0; when several are ready the first in that order wins -,
 * TIMEOUT, ABORT (the aborted branch, or -1 for Abort() on the selector
 * itself), DELETED (the disposed branch), and INVALID with the index of a
 * branch that is not attached to this selector
 *
 ******************************************************************************/
#include "microPlasma.hpp"

using namespace microPlasma;

/*
 * the application side - payloads and the functions the examples call
 */
struct command_t { uint8_t  code;  uint16_t arg;   };
struct sample_t  { uint32_t stamp; float    value; };

void handleCommand( command_t& c );
void revert( command_t& c );
void plot( sample_t& v );
void typed( char k );
void housekeeping();
uint8_t readDataRegister();

/*******************************************************************************
 * 1. local in the task body
 *
 * a selector is typically a local thing: created when the task starts, gone
 * when it ends. that is why SHORT_LIVED is its default - its control block
 * comes from the dynamic end of the heap and leaves no hole behind. when the
 * handle goes out of scope, the control block takes every entry back from the
 * sources by itself; Detach() is not required. three kinds of source here:
 * a queue, a mailbox and a stack - the stack is the natural shape for undo
 ******************************************************************************/
namespace ex1
{
mP::queue<command_t>  commands( 8 );
mP::mailbox<sample_t> latest;
mP::stack<command_t>  undo( 8 );

void body( mP::task *, void * )
{
    mP::selector s;                                     // SHORT_LIVED by default

    s.Attach( commands, latest, undo );                 // in this order: bit 0, 1, 2

    for( ;; )
    {
        int32_t    which;
        mT::result r = mP::select( s, &which, mP_MS2TICKS( 1000 ),
            mP::on( commands, []( command_t& c ) { handleCommand( c ); } ),
            mP::on( latest,   []( sample_t& v )  { plot( v ); } ),
            mP::on( undo,     []( command_t& c ) { revert( c ); } ) );

        switch( r )
        {
            case mT::result::OK:                        // the lambda of branch 'which' has run
                break;

            case mT::result::TIMEOUT:                   // a second without anything
                housekeeping();
                break;

            case mT::result::ABORT:                     // which == -1: somebody called s.Abort()
                if( which < 0 )                         // which >= 0: that source was aborted
                {
                    return;
                }
                break;

            case mT::result::DELETED:                   // branch 'which' was disposed - nothing to wait for any more
                return;

            default:                                    // INVALID: branch 'which' is not attached - a programming error
                return;
        }

    }

}                                                       // s leaves scope: its control block takes the three entries back

mP::task worker( body, 3, 1024 );
}

/*******************************************************************************
 * 2. per call, inside a helper
 *
 * the selector is created, attached, used and destroyed within one call.
 * that costs an allocation for the control block and one per entry, each
 * time - fine for something that happens a few times a second, not for a
 * loop at ten kilohertz. for that, keep the selector (example 3). with
 * mP_SUPPORT_SELECT == 1 nobody else may be watching a and b meanwhile:
 * Attach() would return 0, select() INVALID
 ******************************************************************************/
namespace ex2
{
mT::result receiveEither( mP::queue<command_t>& a, mP::queue<command_t>& b, command_t& out, uint32_t timeout )
{
    mP::selector s;
    int32_t      which;

    s.Attach( a, b );

    return( mP::select( s, &which, timeout,
        mP::on( a, [ &out ]( command_t& c ) { out = c; } ),
        mP::on( b, [ &out ]( command_t& c ) { out = c; } ) ) );
}                                                       // s is gone, a and b are untouched
}

/*******************************************************************************
 * 3. member of a class
 *
 * a selector that lives as long as its owner is not short-lived: give it
 * mT::create::NONE and its control block comes from the static end of the
 * heap, like every other object that is built at startup and stays. the
 * sources are attached once; the destructor may detach them explicitly, or
 * leave that to the control block - both are correct
 ******************************************************************************/
namespace ex3
{
class dispatcher
{
    public:
        dispatcher( mP::queue<command_t>& commands, mP::mailbox<sample_t>& latest ):
            _commands( commands ),
            _latest( latest ),
            _sel( mT::create::NONE )
        {
            _sel.Attach( _commands, _latest );
        }

        ~dispatcher()
        {
            _sel.Detach( _latest, _commands );          // optional - the selector's end of life would do it as well
        }

        /*
         * one round: wait for whichever is ready and handle it
         */
        mT::result run( uint32_t timeout )
        {
            int32_t which;

            return( mP::select( _sel, &which, timeout,
                mP::on( _commands, [ this ]( command_t& c ) { onCommand( c ); } ),
                mP::on( _latest,   [ this ]( sample_t& v )  { onSample( v ); } ) ) );
        }

    private:
        void onCommand( command_t& c );
        void onSample( sample_t& v );

    private:
        mP::queue<command_t>&  _commands;               // held by reference here; a handle copy would do as well
        mP::mailbox<sample_t>& _latest;                 // and would keep the source alive with the dispatcher
        mP::selector           _sel;
};
}

/*******************************************************************************
 * 4. one selector, several tasks
 *
 * two tasks share a selector and select on different subsets of its sources.
 * each select waits on the bits of its own branches only. every wake of the
 * shared selector resumes both tasks - the waker never evaluates - but a task
 * whose bits are not set goes back to sleep inside Wait() without leaving
 * select: a value in 'commands' costs the ui task one re-evaluation, nothing
 * more. 'latest' is a branch of both: both wake, the one that runs first
 * takes the sample, the other finds nothing and waits again. note that this
 * is more than two direct Receive() waiters on a mailbox would see - there
 * only the most urgent one is woken; through a selector every watcher is.
 * one entry per source, however many tasks wait
 ******************************************************************************/
namespace ex4
{
mP::queue<command_t>  commands( 8 );
mP::mailbox<sample_t> latest;
mP::queue<char>       keys( 16 );
mP::selector          shared( mT::create::NONE );     // built at startup, stays

/*
 * from main(), before mP::kernel::Run(): the tasks exist by then, but nothing
 * runs before the kernel does
 */
void init()
{
    shared.Attach( commands, latest, keys );
}

void uiBody( mP::task *, void * )
{
    for( ;; )
    {
        int32_t which;

        mP::select( shared, &which, mT::timeout::INFINITE,
            mP::on( keys,   []( char& k )     { typed( k ); } ),
            mP::on( latest, []( sample_t& v ) { plot( v ); } ) );
    }

}

void controlBody( mP::task *, void * )
{
    for( ;; )
    {
        int32_t which;

        mP::select( shared, &which, mT::timeout::INFINITE,
            mP::on( commands, []( command_t& c ) { handleCommand( c ); } ),
            mP::on( latest,   []( sample_t& v )  { plot( v ); } ) );
    }

}

mP::task ui( uiBody, 2, 1024 );
mP::task control( controlBody, 4, 1024 );
}

/*******************************************************************************
 * 5. static, fed from an ISR
 *
 * a source that an ISR feeds must have that interrupt registered before it
 * is used - Attach() is such a use: it reads the registration and raises the
 * selector's lock level to the core lock, so the ISR's wake-up cannot slip
 * into the selector's critical section. when the last ISR-fed source is
 * detached, the level goes back down. the attaching belongs into an init
 * function that runs after the driver has registered, not into a static
 * constructor
 ******************************************************************************/
namespace ex5
{
mP::queue<uint8_t>   rx( 64 );
mP::queue<command_t> commands( 8 );
mP::selector         s( mT::create::NONE );

extern "C" void USART1_IRQHandler()
{
    uint8_t byte = readDataRegister();

    rx.SendFromISR( byte );                             // wakes a select on rx like any Send would
}

/*
 * from main(), before mP::kernel::Run()
 */
void init()
{
    rx.RegisterIRQn( USART1_IRQn );                     // first: the ISR that feeds the queue
    s.Attach( rx, commands );                           // then: Attach sees it
}

void body( mP::task *, void * )
{
    for( ;; )
    {
        int32_t which;

        mP::select( s, &which, mT::timeout::INFINITE,
            mP::on( rx,       []( uint8_t& b )    { typed( (char) b ); } ),
            mP::on( commands, []( command_t& c )  { handleCommand( c ); } ) );
    }

}

mP::task worker( body, 3, 1024 );
}

/*******************************************************************************
 * 6. WaitForMultiple
 *
 * without lambdas: WaitForMultiple() only tells which handle is ready, the
 * caller receives himself. 'which' is a hint, not a promise - between the
 * wake-up and the Receive() another task may have taken the item, so receive
 * with timeout NONE and look at the result. that gap is what select() with
 * on() closes: there, waiting and taking are one step
 ******************************************************************************/
namespace ex6
{
mP::queue<command_t> commands( 8 );
mP::queue<char>      keys( 16 );

void body( mP::task *, void * )
{
    mP::selector s;

    s.Attach( commands, keys );

    for( ;; )
    {
        int32_t which;                                  // 0: commands, 1: keys - the order of the arguments

        if( mP::WaitForMultiple( s, &which, mT::timeout::INFINITE, commands, keys ) == mT::result::OK )
        {

            if( which == 0 )
            {
                command_t c;

                if( commands.Receive( c, mT::timeout::NONE ) == mT::result::OK )
                {
                    handleCommand( c );
                }

            }
            else
            {
                char k;

                if( keys.Receive( k, mT::timeout::NONE ) == mT::result::OK )
                {
                    typed( k );
                }

            }

        }

    }

}

mP::task worker( body, 3, 1024 );
}

/*******************************************************************************
 * 7. an engine of your own
 *
 * select() takes from queues, mailboxes, dynqueues and stacks. anything else
 * with a pending list can still be attached - a flags object, say - and
 * waited for with the same mechanism: Attach() returns the bits,
 * Watch() the entry the selector planted there. the entry is the selector's
 * and carries the last wake result; take it while the source lives and hold
 * on to it - once the source is disposed it no longer points at the entry,
 * only the selector does. the order of the loop is the whole rule: clear
 * YOUR bits, look at ALL your sources, then wait on YOUR bits. the bits are
 * edges; the sources are the truth.
 *
 * that holds because the selector is the engine's own: nothing else waits
 * on it. on a selector that select() or WaitForMultiple() waits on, a bit
 * means more - while its source holds an item, it is set - and only they
 * may clear it (user manual, 3.8). an engine of your own takes a selector
 * of its own
 *
 * ABORT out of Wait() has three causes, and the selector's two counters tell
 * them apart, exactly as select() does: its own Abort() (aborts changed), an
 * ABORT or DELETED at one of its sources - which releases every waiter of
 * the selector - (events changed: look again), or neither: this task was
 * resumed or aborted
 ******************************************************************************/
namespace ex7
{
const uint32_t LINK_UP = 0x01;

mP::queue<command_t> commands( 8 );
mP::flags            status;

void body( mP::task *, void * )
{
    mP::selector  s;
    uint32_t      mask   = s.Attach( commands, status );    // both bits, or-ed
    mC::watch    *wq     = s.Watch( commands );             // the entry, taken once
    mC::selector *scb_p  = s.OCB();
    uint32_t      aborts = scb_p->aborts;                   // the selector's own Abort() calls
    uint32_t      events = scb_p->events;                   // ABORT and DELETED at its sources

    for( ;; )
    {
        command_t c;
        uint32_t  bits;

        s.Reset( mask );                                // first the edges

        if( commands.Receive( c, mT::timeout::NONE ) == mT::result::OK )
        {
            handleCommand( c );                         // then the truth
            continue;
        }

        if( status.IsSet( LINK_UP ) )
        {
            housekeeping();
        }

        if( wq->result == mT::result::DELETED )
        {
            return;                                     // the queue is gone
        }

        if( s.Wait( mask, mT::await::ANY, &bits, mP_MS2TICKS( 500 ) ) == mT::result::ABORT )
        {

            if( scb_p->aborts != aborts )
            {
                return;                                 // s.Abort() from elsewhere
            }

            if( scb_p->events != events )
            {
                events = scb_p->events;                 // a source was aborted or disposed: look again
                continue;
            }

            return;                                     // this task was resumed or aborted
        }

    }

}

mP::task worker( body, 3, 1024 );
}

/*******************************************************************************
 * 8. two selectors, one source - mP_SUPPORT_SELECT == 2
 *
 * with the switch at 1 a source carries one selector; a second Attach()
 * returns 0. with 2 any number of selectors may watch the same source: every
 * task keeps its own selector and its own bits, so a command wakes the
 * control task's selector and nothing else, and a sample in 'latest' wakes
 * both. this is the shape for tasks that are written independently of each
 * other - example 4 is the shape for tasks that are designed together
 ******************************************************************************/
#if ( mP_SUPPORT_SELECT >= 2 )
namespace ex8
{
mP::mailbox<sample_t> latest;
mP::queue<command_t>  commands( 8 );
mP::queue<char>       keys( 16 );

void controlBody( mP::task *, void * )
{
    mP::selector s;                                     // this task's own

    s.Attach( commands, latest );

    for( ;; )
    {
        int32_t which;

        mP::select( s, &which, mT::timeout::INFINITE,
            mP::on( commands, []( command_t& c ) { handleCommand( c ); } ),
            mP::on( latest,   []( sample_t& v )  { plot( v ); } ) );
    }

}

void uiBody( mP::task *, void * )
{
    mP::selector s;                                     // another one, on the same 'latest'

    s.Attach( keys, latest );

    for( ;; )
    {
        int32_t which;

        mP::select( s, &which, mT::timeout::INFINITE,
            mP::on( keys,   []( char& k )     { typed( k ); } ),
            mP::on( latest, []( sample_t& v ) { plot( v ); } ) );
    }

}

mP::task control( controlBody, 4, 1024 );
mP::task ui( uiBody, 2, 1024 );
}
#endif
