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
 * EXAMPLE 03: a queue carries objects, not bytes
 *******************************************************************************
 *
 * what it shows:
 *   - mP::queue<std::string>: the queue copies or moves the string in, and
 *     moves it out again - constructors and destructors run as they should
 *   - a type that can only be moved, std::unique_ptr, travels just as well
 *   - Receive() with a timeout returns TIMEOUT when nothing comes
 *
 * what to watch:
 *   - Send( name ) copies, the sender keeps its string; Send( std::move( name ) )
 *     or a temporary moves, nothing is copied
 *
 * config: (none)
 *
 ******************************************************************************/
#include "microPlasma.hpp"
#include "example.hpp"
#include <memory>
#include <string>

using namespace microPlasma;

mP::queue<std::string>                names( 4 );
mP::queue< std::unique_ptr<uint32_t> > owned( 2 );

mP::task producer( []( mP::task *, void * )
{
    std::string kept( "a string that is copied" );

    names.Send( kept );
    expect( kept == "a string that is copied", "Send( kept ) copied: the sender's string is unchanged" );

    names.Send( std::string( "a temporary that is moved" ) );
    expect( names.Count() == 2, "two strings wait in the queue" );

    owned.Send( std::make_unique<uint32_t>( 42 ) );
}, 10, example::STACK );

mP::task consumer( []( mP::task *, void * )
{
    std::string s;

    expect( names.Receive( s, 10 ) == mT::result::OK, "the first string arrives" );
    expect( s == "a string that is copied",           "first in, first out" );
    expect( names.Receive( s, 10 ) == mT::result::OK, "the second arrives" );
    expect( s == "a temporary that is moved",         "and it is the one sent second" );
    expect( names.Receive( s, 10 ) == mT::result::TIMEOUT, "nothing more: TIMEOUT after 10 ticks" );
    expect( s == "a temporary that is moved",              "a Receive() that fails leaves the item as it was" );

    std::unique_ptr<uint32_t> p;

    expect( owned.Receive( p, mT::timeout::NONE ) == mT::result::OK, "the unique_ptr arrives" );
    expect( ( p != nullptr ) && ( *p == 42 ),                         "the receiver owns the value now" );
    expect( owned.IsEmpty(),                                          "the queue holds nothing any more" );

    finish();
}, 20, example::STACK );

int main()
{
    mP::kernel::Run();
}
