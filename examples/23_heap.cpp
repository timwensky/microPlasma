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
 * EXAMPLE 23: where the memory comes from
 *******************************************************************************
 *
 * the kernel has one heap. control blocks and stacks of objects that live as
 * long as the system come from its front (static part), those that come and
 * go from its back (dynamic part).
 *
 * what it shows:
 *   - mT::create::SHORT_LIVED puts an object into the dynamic part
 *   - freed blocks go to the garbage collection first; the idle task gives
 *     them back, or mP::kernel::GarbageCollection() at once
 *   - mP::kernel::AddHeapMemory() hands a further block of memory to the heap
 *   - the allocator policy A of a container decides where its payload comes
 *     from - here a policy that counts its calls
 *   - mP_ENABLE_HEAP_ANALYSIS gives the counters mC::heap::CurrentUsedHeap and
 *     friends
 *
 * config: mP_ENABLE_HEAP_ANALYSIS=1
 *
 ******************************************************************************/
#include "microPlasma.hpp"
#include "example.hpp"

using namespace microPlasma;

/*
 * an allocator policy: two static functions, allocate() and deallocate()
 */
struct counting
{
    static inline uint32_t calls = 0;

    static void *allocate( size_t size )
    {
        ++calls;
        return( ::operator new( size ) );
    }

    static void deallocate( void *p )
    {
        ::operator delete( p );
    }
};

uint8_t moreMemory[4096];

mP::task demo( []( mP::task *, void * )
{
    size_t start = mC::heap::CurrentUsedHeap;

    /*
     * an object for a while, in the dynamic part
     */
    {
        mP::queue<uint32_t> transfer( 64, mT::create::SHORT_LIVED );

        expect( mC::heap::CurrentUsedHeap > start, "the queue took control block and ring from the heap" );
    }

    /*
     * gone - but its memory waits in the garbage collection
     */
    mP::kernel::GarbageCollection();
    expect( mC::heap::CurrentUsedHeap == start, "GarbageCollection() gave the blocks back: the heap is where it was" );

    /*
     * more memory for the heap
     */
    size_t freeBefore = mC::heap::CurrentFreeHeap;

    mP::kernel::AddHeapMemory( moreMemory, sizeof( moreMemory ) );
    expect( mC::heap::CurrentFreeHeap > freeBefore, "AddHeapMemory() made the heap larger" );

    /*
     * an allocator policy
     */
    mP::queue<uint32_t, counting> counted( 8 );

    expect( counting::calls == 1, "the queue took its ring through the policy, once" );

    finish();
}, 10, example::STACK );

int main()
{
    mP::kernel::Run();
}
