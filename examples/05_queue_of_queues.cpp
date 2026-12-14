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
 * EXAMPLE 05: a request carries the queue for its answer
 *******************************************************************************
 *
 * a server squares numbers. every client sends its request together with a
 * queue of its own, and the server answers into that queue. server and
 * clients are components: each a class that owns its task and its queue.
 *
 * what it shows:
 *   - a handle is a reference counted copy of one object: the request that
 *     travels through the queue holds a second handle to the client's reply
 *     queue, the same queue, not a new one
 *   - a queue of a type that holds a queue is an ordinary instantiation
 *   - a component creates its task in its constructor. the components are
 *     global objects, constructed before main(); microPlasma is up by then,
 *     and no task runs before mP::kernel::Run()
 *
 * config: (none)
 *
 ******************************************************************************/
#include "microPlasma.hpp"
#include "example.hpp"

using namespace microPlasma;

struct request_t
{
    int            value;
    mP::queue<int> reply;       // a handle: copying it copies the reference
};

class CServer
{
    public:
        static constexpr uint32_t PRIORITY = 10;

    public:
        CServer():
            _requests( 4 ),
            _task( [this]( mP::task *, void * ) { serve(); }, PRIORITY, example::STACK )
        {
        }

        void Ask( int value, mP::queue<int>& reply )
        {
            _requests.Send( request_t { value, reply } );
        }

    private:
        void serve()
        {
            request_t request {};

            while( _requests.Receive( request ) == mT::result::OK )
            {
                request.reply.Send( request.value * request.value );
            }
        }

    private:
        mP::queue<request_t> _requests;
        mP::task             _task;
};

class CClient
{
    public:
        CClient( CServer& server, int value, int expected, uint32_t priority, CClient *before_p = nullptr ):
            _server  ( server ),
            _value   ( value ),
            _expected( expected ),
            _before_p( before_p ),
            _answers ( 1 ),
            _task    ( [this]( mP::task *, void * ) { ask(); }, priority, example::STACK )
        {
        }

        mT::result Done( uint32_t timeout )
        {
            return( _task.Wait( timeout ) );
        }

    private:
        void ask()
        {
            int answer = 0;

            _server.Ask( _value, _answers );

            expect( _answers.Receive( answer, 10 ) == mT::result::OK, "a client got an answer in its own queue" );
            expect( answer == _expected,                              "the square of its own number - nothing mixed up" );

            if( _before_p != nullptr )
            {
                expect( _before_p->Done( 10 ) == mT::result::OK, "the other client has ended" );
                finish();
            }
        }

    private:
        CServer&       _server;
        int            _value;
        int            _expected;
        CClient       *_before_p;
        mP::queue<int> _answers;
        mP::task       _task;
};

/*
 * constructed in this order before main(): the server first, the clients
 * refer to it
 */
CServer server;
CClient clientA( server, 7,  49,  15 );
CClient clientB( server, 12, 144, 16, &clientA );

int main()
{
    mP::kernel::Run();
}
