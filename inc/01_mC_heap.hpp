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
 * microPlasma LEVEL 1: mC::heap
 *
 ******************************************************************************/
#ifndef __mC_heap_HPP__
#define __mC_heap_HPP__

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
 * global inline functions
 *******************************************************************************
 */
#if ( ( mP_HEAP_SIZE > 0 ) && ( mP_EXTERNAL_HEAP_INIT != 0 ) )
extern "C" void HeapInit();
#endif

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

/*
 * fallback for configurations predating mP_HEAP_ALIGNMENT
 */
#ifndef mP_HEAP_ALIGNMENT
    #define mP_HEAP_ALIGNMENT   4
#endif

/**
 * global variables
 *******************************************************************************
 */
#if ( ( mP_HEAP_SIZE > 0 ) && ( mP_USER_PROVIDED_HEAP != 0 ) )
#ifdef __ICCARM__
extern __no_init uint8_t heapMemory[mP_HEAP_SIZE];
#else
extern           uint8_t heapMemory[mP_HEAP_SIZE] __attribute__((section(".noinit")));
#endif
#endif

/**
 * global inline functions
 *******************************************************************************
 */

/**
 * interface & classes
 *******************************************************************************
 */
class heap
{
    public:
    #if( ( mP_HEAP_SIZE > 0 ) && ( mP_ENABLE_HEAP_ANALYSIS != 0 ) )

    #ifdef __ICCARM__
        inline static __no_init size_t MaxUsedHeap;
        inline static __no_init size_t MinFreeHeap;
        inline static __no_init size_t CurrentUsedHeap;
        inline static __no_init size_t CurrentFreeHeap;
    #if ( mP_ENABLE_STATIC_RECYCLE != 0 )
        inline static __no_init size_t MaxPoolHeap;
        inline static __no_init size_t CurrentPoolHeap;
    #endif
    #else
        // gcc: declared only, defined once in microPlasma.cpp - see the NOTE at heap::_head_p
        static                  size_t MaxUsedHeap;
        static                  size_t MinFreeHeap;
        static                  size_t CurrentUsedHeap;
        static                  size_t CurrentFreeHeap;
    #if ( mP_ENABLE_STATIC_RECYCLE != 0 )
        static                  size_t MaxPoolHeap;
        static                  size_t CurrentPoolHeap;
    #endif
    #endif

    #endif

    public:
        struct memlnk_t
        {
            size_t    size;
            memlnk_t *next_p;
        };

#if ( mP_GARBAGE_COLLECTION != 0 )
#if ( mP_GARBAGE_COLLECTION != UINT32_MAX )

        class gc: public dll::node<gc>
        {
            friend class heap;

            protected:
                static dll::list<gc>   gcs;
                std::function<bool ()> collect;

            protected:
                gc( const uint32_t max = UINT32_MAX )
                    : _max( max ),
                      _garbage_p( nullptr ),
                      _memsize( 0 )
                {
                    LockScheduler()
                    {
                        gcs.AddTail( this );
                    }
                    UnlockScheduler();
                }

            public:
                gc( const std::function<bool ()>& collector, const uint32_t max = UINT32_MAX )
                    : gc( max )
                {
                    collect = collector;
                }

                ~gc()
                {
                    LockScheduler()
                    {
                        gcs.Remove( this );
                    }
                    UnlockScheduler();
                }

                void add( void *mem_p )
                {
                    garbage_t *garbage_p = (garbage_t *) mem_p;

                    garbage_p->next_p = _garbage_p;
                    _garbage_p        = garbage_p;
                    _memsize         += heap::bruttosize( mem_p );

                    if( _memsize > _max )
                    {
                        collect();
                    }

                }

                void *remove()
                {

                    if( _garbage_p != nullptr )
                    {
                        garbage_t *garbage_p = _garbage_p;

                        _memsize  -= heap::bruttosize( garbage_p );
                        _garbage_p = _garbage_p->next_p;

                        return( garbage_p );
                    }

                    return( nullptr );
                }

            private:
                struct garbage_t
                {
                    garbage_t *next_p;
                };

            private:
                const uint32_t _max;

            private:
                garbage_t     *_garbage_p;
                uint32_t       _memsize;
        };

#else   // #if ( mP_GARBAGE_COLLECTION != UINT32_MAX )

        class gc: public dll::node<gc>
        {
            friend class heap;

            protected:
                static dll::list<gc>   gcs;
                std::function<bool ()> collect;

            protected:
                gc( const uint32_t max = UINT32_MAX )
                    : _mask( 0 )
                {
                    (void) max;

                    for( uint32_t i = 0; i < GMAX; ++i )
                    {
                        _garbage_p[i] = nullptr;
                    }

                    LockScheduler()
                    {
                        gcs.AddTail( this );
                    }
                    UnlockScheduler();
                }

            public:
                gc( const std::function<bool ()>& collector, const uint32_t max = UINT32_MAX )
                    : gc( max )
                {
                    collect = collector;
                }

                ~gc()
                {
                    LockScheduler()
                    {
                        gcs.Remove( this );
                    }
                    UnlockScheduler();
                }

                void add( void *mem_p )
                {
                    garbage_t *garbage_p = (garbage_t *) mem_p;
                    uint32_t   size      = heap::memsize( mem_p );
                    uint32_t   index     = 31 - __CLZ( size );

                    if( index > GMAX - 1 )
                    {
                        index = GMAX - 1;
                    }

                    garbage_p->next_p = _garbage_p[index];
                    _garbage_p[index] = garbage_p;
                    _mask            |= ( (uint32_t) 1 << index );
                }

                void *remove()
                {

                    if( _mask != 0 )
                    {
                        uint32_t   index     = 31 - __CLZ( _mask );
                        garbage_t *garbage_p = _garbage_p[index];

                        if( _garbage_p[index] = garbage_p->next_p; garbage_p->next_p == nullptr )
                        {
                            _mask &= ~( (uint32_t) 1 << index );
                        }

                        return( garbage_p );
                    }

                    return( nullptr );
                }

                void *remove( uint32_t size )
                {
                    size +=  ( ALIGNMENT - 1 );
                    size &= ~( ALIGNMENT - 1 );

                    uint32_t   index      = 31 - __CLZ( size );
                    garbage_t *previous_p = nullptr;
                    garbage_t *garbage_p;

                    if( index > GMAX - 1 )
                    {
                        index = GMAX - 1;
                    }

                    for( garbage_p = _garbage_p[index]; garbage_p != nullptr; garbage_p = garbage_p->next_p )
                    {

                        if( heap::memsize( garbage_p ) >= size )
                        {

                            if( previous_p != nullptr )
                            {
                                previous_p->next_p = garbage_p->next_p;
                            }
                            else if( _garbage_p[index] = garbage_p->next_p; garbage_p->next_p == nullptr )
                            {
                                _mask &= ~( (uint32_t) 1 << index );
                            }

                            break;
                        }

                        previous_p = garbage_p;
                    }

                    return( garbage_p );
                }

            private:
                struct garbage_t
                {
                    garbage_t *next_p;
                };

            private:
                static const uint32_t GMAX = 17;

            private:
                garbage_t *_garbage_p[GMAX];
                uint32_t   _mask;
        };

#endif  // #if ( mP_GARBAGE_COLLECTION != UINT32_MAX )
#endif  // #if ( mP_GARBAGE_COLLECTION != 0 )

#if ( mP_ENABLE_STATIC_RECYCLE != 0 )
        /*
         * static-recycle pool
         * ===================
         *
         * staticalloc() allocates at the heap-front, heapAlloc() at the tail.
         * this separation keeps the front-most dynamic free-block large and
         * contiguous, giving heapAlloc() typical-O(1) behaviour. freeing a
         * static block back into the dynamic free-list would puncture a hole
         * into the static region, breaking that property.
         *
         * the pool is a holding area for freed static blocks: a size-sorted
         * (ascending) singly-linked list using the same memlnk_t header
         * layout as the dynamic free-list. first-fit on this list is
         * therefore best-fit. blocks in the pool carry no marker bit -
         * memfree() routes a freed block geometrically (address relative
         * to head_p), staticalloc() consults the pool before falling back
         * to heapStaticAlloc().
         *
         * strategy: head_p adjacency only, no pool-internal coalescing.
         * memfree() routes head_p-adjacent static blocks straight back to
         * the dynamic free-list (preserves the large-front invariant).
         * everything else stays in the pool. we do not scan the pool for
         * address-adjacent neighbours of a freed block - the pool is
         * size-sorted, so such hits would be coincidental for full
         * O(N_pool) cost.
         *
         * pool size may grow monotonically. blocks that never get reused
         * via a matching staticalloc() and never become head_p-adjacent
         * stay in the pool for the lifetime of the system. this is
         * acceptable because staticalloc is designed for long-lived
         * objects (tasks, mutexes, queues) that typically are not freed at
         * all. a non-empty pool indicates unusual teardown patterns, not a
         * bug. LIFO teardown is fully reclaimed (every free is
         * head_p-adjacent at the moment of its free).
         */
        class spool
        {
            friend class heap;

            private:
                /*
                 * no constructor: _spool is __no_init (see bottom of file)
                 * so its state survives a soft-reset, identical to
                 * heap::_head_p / heap::heapMemory. a member-initializer
                 * would defeat that - C++ runs the constructor anyway and
                 * would overwrite __no_init storage at static-init time.
                 * heap::initialize() sets _spool._head_p = nullptr explicitly.
                 */

                /*
                 * insert a freed static block into the size-sorted pool.
                 * the memfree wrapper has already determined the block is
                 * a true pool candidate (in the static region, not adjacent
                 * to head_p) and provisionally accounted it as pool:
                 *   CurrentUsedHeap -= size, CurrentPoolHeap += size
                 */
                void add( void *mem_p )
                {
                    memlnk_t *lnk_p = (memlnk_t *) ( ( (uint8_t *) mem_p ) - OVERHEAD );
                    memlnk_t *prev_p = nullptr;
                    memlnk_t *next_p;

                    for( next_p = _head_p; ( next_p != nullptr ) && ( next_p->size < lnk_p->size ); next_p = next_p->next_p )
                    {
                        prev_p = next_p;
                    }

                    insertAfter( prev_p, lnk_p, _head_p );
                }

                /*
                 * first-fit lookup (= best-fit due to ascending size-sort).
                 * size is the gross size including OVERHEAD. on hit, decrements
                 * CurrentPoolHeap; the caller accounts the user-portion against
                 * CurrentUsedHeap.
                 */
                void *remove( size_t size )
                {
                    memlnk_t *prev_p = nullptr;
                    memlnk_t *lnk_p;

                    for( lnk_p = _head_p; ( lnk_p != nullptr ) && ( lnk_p->size < size ); lnk_p = lnk_p->next_p )
                    {
                        prev_p = lnk_p;
                    }

                    if( lnk_p != nullptr )
                    {
                    #if( mP_ENABLE_HEAP_ANALYSIS != 0 )
                        CurrentPoolHeap -= lnk_p->size;
                    #endif

                        removeAfter( prev_p, _head_p );

                        lnk_p = (memlnk_t *) ( ( (uint8_t *) lnk_p ) + OVERHEAD );
                    }

                    return( (void *) lnk_p );
                }

            private:
                memlnk_t *_head_p;
        };
#endif  // #if ( mP_ENABLE_STATIC_RECYCLE != 0 )

    public:
        static const uint32_t ALIGNMENT = mP_HEAP_ALIGNMENT;
        static const uint32_t OVERHEAD  = ( sizeof( memlnk_t::size ) + ALIGNMENT - 1 ) & ~( ALIGNMENT - 1 );
        static const uint32_t MIN_SIZE  = OVERHEAD + ALIGNMENT;

        /*
         * configuration check
         *******************************************************************
         * both properties are relied upon by every size calculation of the
         * heap, which rounds with size &= ~( ALIGNMENT - 1 ) and stores the
         * block size in a size_t placed in front of each block
         */
        static_assert( ALIGNMENT >= 4,
                       "mP_HEAP_ALIGNMENT must not be less than 4: the block header holds a size_t" );

        static_assert( ( ALIGNMENT & ( ALIGNMENT - 1 ) ) == 0,
                       "mP_HEAP_ALIGNMENT must be a power of 2: the heap rounds with size &= ~( ALIGNMENT - 1 )" );

        /*
         * the static recycle pool only exists on top of the microPlasma
         * heap: it recycles blocks of the static region, which is the
         * front of that heap. without the heap there is no static region
         * at all - staticalloc() is plain malloc() - so the pool would be
         * dead code referencing statics that are not even declared.
         */
        static_assert( ( mP_HEAP_SIZE > 0 ) || ( mP_ENABLE_STATIC_RECYCLE == 0 ),
                       "mP_ENABLE_STATIC_RECYCLE requires mP_HEAP_SIZE > 0: without the microPlasma heap there is no static region, staticalloc() is plain malloc()" );

        /*
         * mP_APPLICATION_HEAP is a mode selector AND a size in one value:
         * 0 and 1 select a mode, anything above is the byte size of a user
         * provided heap. a value between 2 and MIN_SIZE - 1 therefore reads
         * as a size that cannot even hold the first block header, and
         * heapInitialize() would write a whole memlnk_t into it
         */
    #if defined( mP_APPLICATION_HEAP )
        static_assert( ( mP_APPLICATION_HEAP <= 1 ) || ( mP_APPLICATION_HEAP >= MIN_SIZE ),
                       "mP_APPLICATION_HEAP: values above 1 are a heap SIZE, and that size must be at least mC::heap::MIN_SIZE" );
    #endif

    public:
        heap()          { }
        virtual ~heap() { }

        /**
         * microPlasma heap, globally accessable
         ***********************************************************************
         */
        mP_INLINE
        static void *memalloc( size_t size )
        {
            uint8_t *mem_p;
        #if( ( mP_HEAP_SIZE > 0 ) && ( mP_ENABLE_HEAP_ANALYSIS != 0 ) )
            /*
             * NOTE
             * a block handed back by the gc was never returned to the free
             * list, so it is STILL counted in CurrentUsedHeap - booking it a
             * second time would let CurrentFreeHeap underflow. only a block
             * that really came from heapAlloc() may be accounted below.
             * same reasoning as the note in mA::heap::malloc()
             */
            bool accountable = true;
        #endif

            LockScheduler()
            {
            #if ( mP_HEAP_SIZE > 0 )

            #if ( mP_EXTERNAL_HEAP_INIT == 0 )
                static memlnk_t*& head_p = initialize();                // 'initialize on first use' ideom

                #if ( mP_GARBAGE_COLLECTION == UINT32_MAX )
                    if( mem_p = (uint8_t *) _gc.remove( size ); mem_p == nullptr )
                    {
                        mem_p = (uint8_t *) heapAlloc( head_p, size );
                    }
                #if( mP_ENABLE_HEAP_ANALYSIS != 0 )
                    else
                    {
                        accountable = false;
                    }
                #endif
                #else
                    mem_p = (uint8_t *) heapAlloc( head_p, size );
                #endif

            #else

                #if ( mP_GARBAGE_COLLECTION == UINT32_MAX )
                    if( mem_p = (uint8_t *) _gc.remove( size ); mem_p == nullptr )
                    {
                        mem_p = (uint8_t *) heapAlloc( _head_p, size );
                    }
                #if( mP_ENABLE_HEAP_ANALYSIS != 0 )
                    else
                    {
                        accountable = false;
                    }
                #endif
                #else
                    mem_p = (uint8_t *) heapAlloc( _head_p, size );
                #endif

            #endif

            #if( mP_ENABLE_HEAP_ANALYSIS != 0 )
                if( ( mem_p != nullptr ) && ( accountable ) )
                {
                    size             = bruttosize( mem_p );
                    CurrentUsedHeap += size;
                    CurrentFreeHeap -= size;

                    if( MaxUsedHeap < CurrentUsedHeap )
                    {
                        MaxUsedHeap = CurrentUsedHeap;
                    }

                    if( MinFreeHeap > CurrentFreeHeap )
                    {
                        MinFreeHeap = CurrentFreeHeap;
                    }

                }
            #endif

            #else
                size  += OVERHEAD + ALIGNMENT - 1;
                size  &= ~( ALIGNMENT - 1 );
                mem_p  = (uint8_t *) malloc( size );

                if( mem_p != nullptr )
                {
                    ( (memlnk_t *) mem_p )->size = size;
                    mem_p                       += OVERHEAD;
                }
            #endif
            }
            UnlockScheduler();

            return( (void *) mem_p );
        }

        /**
         * microPlasma static heap, globally accessable
         ***********************************************************************
         *
         * with mP_ENABLE_STATIC_RECYCLE != 0: the pool is consulted first;
         * on hit the block is reused (split if remainder >= MIN_SIZE), on
         * miss heapStaticAlloc serves from the front of the dynamic
         * free-list. no marker bit needed - blocks live in the static
         * region (before head_p), so memfree() routes them via geometric
         * address test.
         */
        mP_INLINE
        static void *staticalloc( size_t size )
        {
            uint8_t *mem_p;

            LockScheduler()
            {
            #if ( mP_HEAP_SIZE > 0 )

            #if ( mP_ENABLE_STATIC_RECYCLE == 0 )

            #if ( mP_EXTERNAL_HEAP_INIT == 0 )
                static memlnk_t*& head_p = initialize();                // 'initialize on first use' ideom

                mem_p = (uint8_t *) heapStaticAlloc( head_p, size );
            #else
                mem_p = (uint8_t *) heapStaticAlloc( _head_p, size );
            #endif

            #if( mP_ENABLE_HEAP_ANALYSIS != 0 )
                if( mem_p != nullptr )
                {
                    size             = bruttosize( mem_p );
                    CurrentUsedHeap += size;
                    CurrentFreeHeap -= size;

                    if( MaxUsedHeap < CurrentUsedHeap )
                    {
                        MaxUsedHeap = CurrentUsedHeap;
                    }

                    if( MinFreeHeap > CurrentFreeHeap )
                    {
                        MinFreeHeap = CurrentFreeHeap;
                    }

                }
            #endif

            #else  // mP_ENABLE_STATIC_RECYCLE != 0
                /*
                 * try the pool first; on miss, fall through to
                 * heapStaticAlloc. poolStaticAlloc() is factored out as
                 * a separate (non-inline) function to keep staticalloc()
                 * compact - the pool-hit/split sequence is the bulk of
                 * the recycle path and reads cleaner behind its own
                 * boundary. either way the result lives in the static
                 * region (before head_p), so memfree() recognises it as
                 * static via the geometric address test - no marker bit.
                 */
            #if ( mP_EXTERNAL_HEAP_INIT == 0 )
                /*
                 * initialize-on-first-use: must run before _spool is read,
                 * since _spool is __no_init.
                 */
                static memlnk_t*& head_p = initialize();
            #endif

                if( mem_p = (uint8_t *) poolStaticAlloc( size ); mem_p == nullptr )
                {
                    /*
                     * pool miss: fall back to heapStaticAlloc.
                     */
                #if ( mP_EXTERNAL_HEAP_INIT == 0 )
                    mem_p = (uint8_t *) heapStaticAlloc( head_p, size );
                #else
                    mem_p = (uint8_t *) heapStaticAlloc( _head_p, size );
                #endif

                #if( mP_ENABLE_HEAP_ANALYSIS != 0 )
                    if( mem_p != nullptr )
                    {
                        size             = bruttosize( (void *) mem_p );
                        CurrentUsedHeap += size;
                        CurrentFreeHeap -= size;

                        if( MaxUsedHeap < CurrentUsedHeap )
                        {
                            MaxUsedHeap = CurrentUsedHeap;
                        }

                        if( MinFreeHeap > CurrentFreeHeap )
                        {
                            MinFreeHeap = CurrentFreeHeap;
                        }

                    }
                #endif

                }

            #endif  // mP_ENABLE_STATIC_RECYCLE

            #else
                size  += OVERHEAD + ALIGNMENT - 1;
                size  &= ~( ALIGNMENT - 1 );
                mem_p  = (uint8_t *) malloc( size );

                if( mem_p != nullptr )
                {
                    ( (memlnk_t *) mem_p )->size = size;
                    mem_p                       += OVERHEAD;
                }
            #endif
            }
            UnlockScheduler();

            return( (void *) mem_p );
        }

#if ( mP_GARBAGE_COLLECTION != 0 )
        mP_INLINE
        static void memfree( void *mem_p )
        {
            LockScheduler()
            {
            #if ( mP_ENABLE_STATIC_RECYCLE == 0 )
                /*
                 * add the memory pointer to the garbage collector
                 */
                _gc.add( mem_p );
            #else
                /*
                 * geometric routing without a marker bit:
                 *  - static block in the middle of the static region (before
                 *    head_p, with a gap to head_p): route into the pool.
                 *    static blocks must never enter the gc - gc reuse via
                 *    memalloc would punch a hole into the static region.
                 *  - everything else: garbage collector. when gc is enabled
                 *    it is the canonical drain - even head_p-adjacent static
                 *    blocks go through it (the gc later calls __memfree,
                 *    which coalesces them into head_p via heapFree).
                 */
                memlnk_t *lnk_p = (memlnk_t *) ( ( (uint8_t *) mem_p ) - OVERHEAD );

                if( ( _head_p != nullptr ) &&
                    ( lnk_p   <  _head_p ) &&
                    ( ( ( (uint8_t *) lnk_p ) + lnk_p->size ) != (uint8_t *) _head_p ) )
                {
                    /*
                     * static block in the middle of the static region: pool.
                     */
                #if( mP_ENABLE_HEAP_ANALYSIS != 0 )
                    size_t size      = lnk_p->size;
                    CurrentUsedHeap -= size;
                    CurrentPoolHeap += size;

                    if( MaxPoolHeap < CurrentPoolHeap )
                    {
                        MaxPoolHeap = CurrentPoolHeap;
                    }
                #endif

                    _spool.add( mem_p );
                }
                else
                {
                    /*
                     * dynamic block, static block adjacent to head_p, or
                     * empty free-list: hand to the garbage collector.
                     */
                    _gc.add( mem_p );
                }
            #endif
            }
            UnlockScheduler();
        }

        mP_INLINE
        static void __memfree( void *mem_p )
#else
        mP_INLINE
        static void memfree( void *mem_p )
#endif
        {
            LockScheduler()
            {
            #if ( mP_HEAP_SIZE > 0 )

            #if ( ( mP_GARBAGE_COLLECTION != 0 ) || ( mP_ENABLE_STATIC_RECYCLE == 0 ) )
                /*
                 * __memfree (gc mode), or static-recycle disabled. either
                 * way no routing - just feed the dynamic free-list.
                 */
            #if( mP_ENABLE_HEAP_ANALYSIS != 0 )
                size_t size      = bruttosize( mem_p );
                CurrentUsedHeap -= size;
                CurrentFreeHeap += size;
            #endif

                heapFree( mem_p, _head_p );

            #else  // no gc, but static-recycle enabled - memfree must route
                /*
                 * geometric routing - mirrors memfree-with-gc above, but
                 * with heapFree as the canonical drain instead of _gc.
                 */
                memlnk_t *lnk_p = (memlnk_t *) ( ( (uint8_t *) mem_p ) - OVERHEAD );

                if( ( _head_p != nullptr ) &&
                    ( lnk_p   <  _head_p ) &&
                    ( ( ( (uint8_t *) lnk_p ) + lnk_p->size ) != (uint8_t *) _head_p ) )
                {
                #if( mP_ENABLE_HEAP_ANALYSIS != 0 )
                    size_t size      = lnk_p->size;
                    CurrentUsedHeap -= size;
                    CurrentPoolHeap += size;

                    if( MaxPoolHeap < CurrentPoolHeap )
                    {
                        MaxPoolHeap = CurrentPoolHeap;
                    }
                #endif

                    _spool.add( mem_p );
                }
                else
                {
                #if( mP_ENABLE_HEAP_ANALYSIS != 0 )
                    size_t size      = lnk_p->size;
                    CurrentUsedHeap -= size;
                    CurrentFreeHeap += size;
                #endif

                    heapFree( mem_p, _head_p );
                }
            #endif  // gc / static-recycle routing

            #else
                uint8_t *free_p = ( (uint8_t *) mem_p ) - OVERHEAD;
                free( free_p );
            #endif
            }
            UnlockScheduler();
        }

        /*
         * memrealloc operates on dynamic blocks only. passing a static
         * block (from staticalloc) violates the contract: heapFree would
         * insert it "before head_p" and break the address-sort invariant,
         * and the counters would diverge. user is trusted - we do not check.
         */
        mP_INLINE
        static void *memrealloc( void *mem_p, size_t size )
        {
            LockScheduler()
            {
            #if ( mP_HEAP_SIZE > 0 )

            #if( mP_ENABLE_HEAP_ANALYSIS != 0 )
                size_t previous  = bruttosize( mem_p );
                CurrentUsedHeap -= previous;
                CurrentFreeHeap += previous;
            #endif

                heapFree( mem_p, _head_p );
                mem_p = heapAlloc( _head_p, size );

            #if( mP_ENABLE_HEAP_ANALYSIS != 0 )
                if( mem_p != nullptr )
                {
                    size             = bruttosize( mem_p );
                    CurrentUsedHeap += size;
                    CurrentFreeHeap -= size;

                    if( MaxUsedHeap < CurrentUsedHeap )
                    {
                        MaxUsedHeap = CurrentUsedHeap;
                    }

                    if( MinFreeHeap > CurrentFreeHeap )
                    {
                        MinFreeHeap = CurrentFreeHeap;
                    }

                }
            #endif

            #else
                uint8_t *free_p = ( (uint8_t *) mem_p ) - OVERHEAD;
                free( free_p );

                size  += OVERHEAD + ALIGNMENT - 1;
                size  &= ~( ALIGNMENT - 1 );
                mem_p  = (uint8_t *) malloc( size );

                if( mem_p != nullptr )
                {
                    ( (memlnk_t *) mem_p )->size = size;
                    mem_p                       += OVERHEAD;
                }
            #endif
            }
            UnlockScheduler();

            return( mem_p );
        }

    public:
        mP_INLINE
        static size_t memsize( const void *mem_p )
        {
            memlnk_t *lnk_p = (memlnk_t *) ( ( (uint8_t *) mem_p ) - OVERHEAD );

            return( lnk_p->size - OVERHEAD );
        }

        mP_INLINE
        static size_t bruttosize( const void *mem_p )
        {
            memlnk_t *lnk_p = (memlnk_t *) ( ( (uint8_t *) mem_p ) - OVERHEAD );

            return( lnk_p->size );
        }

        /*
         * add extra memory to the heap
         */
        mP_INLINE
        static void addmemory( void * const mem_p, size_t size )
        {
        #if ( mP_HEAP_SIZE > 0 )
            memlnk_t *block_p   = heapInitialize( mem_p, size );
            void     *address_p = ( (uint8_t *) block_p ) + OVERHEAD;

        #if( mP_ENABLE_HEAP_ANALYSIS != 0 )
            /*
             * the region is free from this moment on, so it enlarges the heap.
             * MinFreeHeap is a low water mark and must NOT be raised
             */
            size_t    added     = block_p->size;
        #endif

            LockScheduler()
            {
                heapFree( address_p, _head_p );

            #if( mP_ENABLE_HEAP_ANALYSIS != 0 )
                CurrentFreeHeap += added;
            #endif
            }
            UnlockScheduler();
        #endif
        }

        /**
         * reusable heap functions to implement multiple heaps
         ***********************************************************************
         * WARNING
         * do not call these functions to allocate heap memory
         * these functions are only ment to implement other heaps
         */

        /*
         * normal heap allocation (malloc, operator new)
         * allocates memory at the end of the heap
         */

    public:
        static void *heapAlloc( memlnk_t*& head_p, size_t size )
        {
            memlnk_t *prev_p = nullptr;
            memlnk_t *lnk_p;

            size += OVERHEAD + ALIGNMENT - 1;
            size &= ~( ALIGNMENT - 1 );

            /*
             * find an empty entry of appropriate size
             */
            for( lnk_p = head_p; ( lnk_p != nullptr ) && ( lnk_p->size < size ); lnk_p = lnk_p->next_p )
            {
                prev_p = lnk_p;
            }

            /*
             * check if an empty entry was found
             */
            if( lnk_p != nullptr )
            {
                /*
                 * check if the entry shall be split
                 */
                if( lnk_p->size - size >= MIN_SIZE )
                {
                    /*
                     * entry can be split
                     */
                    lnk_p->size -= size;
                    lnk_p        = (memlnk_t *) ( ( (uint8_t *) lnk_p ) + lnk_p->size );
                    lnk_p->size  = size;
                }
                else
                {
                    /*
                     * entry cannot be split:
                     * remove entry from the free list
                     */
                    removeAfter( prev_p, head_p );
                }

                lnk_p = (memlnk_t *) ( ( (uint8_t *) lnk_p ) + OVERHEAD );
            }

            return( (void *) lnk_p );
        }

        /*
         * static heap allocation
         * allocates memory at the beginning of the heap
         * using this function for long term memory (task stacks, queue memory, etc.)
         * helps to have less fragmentation due to long term blocking of memory
         */
        static void *heapStaticAlloc( memlnk_t*& head_p, size_t size )
        {
            memlnk_t *prev_p = nullptr;
            memlnk_t *lnk_p;

            size += OVERHEAD + ALIGNMENT - 1;
            size &= ~( ALIGNMENT - 1 );

            /*
             * find an empty entry of appropriate size
             */
            for( lnk_p = head_p; ( lnk_p != nullptr ) && ( lnk_p->size < size ); lnk_p = lnk_p->next_p )
            {
                prev_p = lnk_p;
            }

            /*
             * check if an empty entry was found
             */
            if( lnk_p != nullptr )
            {
                /*
                 * remove entry from the free list
                 */
                removeAfter( prev_p, head_p );

                /*
                 * check if the entry shall be split
                 */
                if( lnk_p->size - size >= MIN_SIZE )
                {
                    /*
                     * entry can be split
                     */
                    memlnk_t *split_p = (memlnk_t *) ( ( (uint8_t *) lnk_p ) + size );

                    split_p->size = lnk_p->size - size;
                    lnk_p->size   = size;

                    /*
                     * insert split entry into the free list
                     */
                    insertAfter( prev_p, split_p, head_p );
                }

                lnk_p = (memlnk_t *) ( ( (uint8_t *) lnk_p ) + OVERHEAD );
            }

            return( (void *) lnk_p );
        }

        static void heapFree( void *mem_p, memlnk_t*& head_p )
        {
            memlnk_t *free_p = (memlnk_t *) ( ( (uint8_t *) mem_p ) - OVERHEAD );
            memlnk_t *prev_p = nullptr;
            memlnk_t *next_p;

            /*
             * find an empty entry right before & right after the memory pointer to be freed
             */
            for( next_p = head_p; ( next_p != nullptr ) && ( next_p < free_p ); next_p = next_p->next_p )
            {
                prev_p = next_p;
            }

            /*
             * can the next memory pointer be combined with the new one?
             * NOTE
             * will work fine for next_p == nullptr
             */
            if( ( (uint8_t *) free_p ) + free_p->size == (uint8_t *) next_p )
            {
                /*
                 * add the size of the next block to the size of the block to be freed
                 */
                free_p->size += next_p->size;

                /*
                 * remove the next block (next_p) from the free memory list
                 */
                removeAfter( prev_p, head_p );
            }

            /*
             * can the previous memory pointer be combined with the new one?
             */
            if( ( prev_p != nullptr ) && ( ( (uint8_t *) prev_p ) + prev_p->size == (uint8_t *) free_p ) )
            {
                /*
                 * add the size of the block to be freed to the previous block
                 */
                prev_p->size += free_p->size;
            }
            else
            {
                /*
                 * insert the new memory pointer into the free list
                 */
                insertAfter( prev_p, free_p, head_p );
            }

        }

        static size_t memAvailable( memlnk_t*& head_p )
        {
            size_t size = 0;

            for( memlnk_t *mem_p = head_p; mem_p != nullptr; mem_p = mem_p->next_p )
            {

                if( size < mem_p->size )
                {
                    size = mem_p->size;
                }

            }

            /*
             * NOTE
             * an empty free list must not underflow: size is still 0 here and
             * 0 - OVERHEAD would report almost 4 GB as the largest block
             */
            return( ( size != 0 ) ? ( size - OVERHEAD ) : 0 );
        }

        static size_t totalAvailable( memlnk_t*& head_p )
        {
            size_t size = 0;

            for( memlnk_t *mem_p = head_p; mem_p != nullptr; mem_p = mem_p->next_p )
            {
                size += mem_p->size - OVERHEAD;
            }

            return( size );
        }

        static memlnk_t *heapInitialize( void * const mem_p, size_t size )
        {
            uint8_t  *address = (uint8_t *) mem_p;
            uint8_t  *origin  = address;
            memlnk_t *head_p;

            address       += ALIGNMENT - 1;
            address       -= ( (uint32_t) address % ALIGNMENT );
            size          -= address - origin;
            size          -= ( size % ALIGNMENT );

            head_p         = (memlnk_t *) address;
            head_p->size   = size;
            head_p->next_p = nullptr;

            return( head_p );
        }

    #if ( mP_ENABLE_STATIC_RECYCLE != 0 )
        private:
            /*
             * pool path of staticalloc(). factored out non-inline (see
             * staticalloc() for rationale). returns user-pointer or
             * nullptr on miss. on hit, splits the block if remainder
             * >= MIN_SIZE and puts the remainder back into the pool.
             * caller must hold LockScheduler.
             */
            static void *poolStaticAlloc( size_t size )
            {
                size_t grossSize  = size + OVERHEAD + ALIGNMENT - 1;
                       grossSize &= ~( ALIGNMENT - 1 );

                uint8_t *mem_p = (uint8_t *) _spool.remove( grossSize );

                if( mem_p != nullptr )
                {
                    /*
                     * recover the header to read the actual block size,
                     * which may be larger than grossSize.
                     */
                    memlnk_t *hit_p = (memlnk_t *) ( mem_p - OVERHEAD );
                    size_t    hsize = hit_p->size;

                    if( hsize - grossSize >= MIN_SIZE )
                    {
                        memlnk_t *split_p = (memlnk_t *) ( ( (uint8_t *) hit_p ) + grossSize );

                        split_p->size = hsize - grossSize;
                        hit_p->size   = grossSize;

                        /*
                         * put the split remainder back into the pool.
                         * the remainder sits in the static region (just
                         * above hit_p), not adjacent to head_p. spool::add
                         * requires the caller to have provisionally
                         * accounted the block as pool.
                         */
                    #if( mP_ENABLE_HEAP_ANALYSIS != 0 )
                        CurrentPoolHeap += split_p->size;

                        if( MaxPoolHeap < CurrentPoolHeap )
                        {
                            MaxPoolHeap = CurrentPoolHeap;
                        }
                    #endif

                        _spool.add( (void *) ( ( (uint8_t *) split_p ) + OVERHEAD ) );
                    }

                #if( mP_ENABLE_HEAP_ANALYSIS != 0 )
                    /*
                     * spool::remove already subtracted the original block
                     * size from CurrentPoolHeap; on split we added the
                     * remainder back above. bump CurrentUsedHeap by the
                     * user-visible block size.
                     */
                    {
                        size_t accounted = hit_p->size;

                        CurrentUsedHeap += accounted;

                        if( MaxUsedHeap < CurrentUsedHeap )
                        {
                            MaxUsedHeap = CurrentUsedHeap;
                        }

                    }
                #endif
                }

                return( (void *) mem_p );
            }
    #endif

    protected:
    #if ( mP_GARBAGE_COLLECTION != 0 )
        static bool garbageCollection()
        {
            bool collected = false;

            LockScheduler()
            {

                for( gc *gc_p = gc::gcs.GetHead(); ( gc_p != nullptr ) && ( !collected ); gc_p = gc::gcs.GetNext( gc_p ) )
                {
                    collected = gc_p->collect();
                }

            }
            UnlockScheduler();

            return( collected );
        }
    #else
        /*
         * no-op stub when gc is disabled - keeps the API stable for the
         * idle task caller.
         */
        mP_INLINE
        static bool garbageCollection()
        {
            return( false );
        }
    #endif

    private:
    #if ( mP_HEAP_SIZE > 0 )
        /*
         * NOTE
         * gcc: _head_p, heapMemory, _spool and the analysis counters are only
         * declared here and defined once, in microPlasma.cpp. as inline
         * variables in the section .noinit they would lose their comdat group
         * - gcc leaves the type of that section to the assembler and drops the
         * name of the group with it: every unit using the heap would keep a
         * copy of it unless the linker removes unused sections, and a
         * heapMemory of the application in .noinit (mP_USER_PROVIDED_HEAP)
         * would not compile in a unit that uses the heap ("section type
         * conflict"). a section name of their own keeps the group but makes
         * the section progbits: the assembler warns for .noinit.<name>, and
         * the heap lands in the image in flash unless the linker script takes
         * it into a NOLOAD section. IAR is not affected
         */
        #ifdef __ICCARM__
        static inline __no_init memlnk_t *_head_p;
        #else
        static                  memlnk_t *_head_p;
        #endif

    #if ( mP_USER_PROVIDED_HEAP == 0 )
        /*
         * NOTE
         * no alignment attribute here, and none is needed: heapInitialize()
         * aligns the base up and rounds the size down itself, so the array may
         * start anywhere. an alignas would save at most ALIGNMENT - 1 bytes,
         * and ICCARM rejects it next to __no_init anyway
         */
        #ifdef __ICCARM__
        static inline __no_init uint8_t   heapMemory[mP_HEAP_SIZE];
        #else
        static                  uint8_t   heapMemory[mP_HEAP_SIZE];
        #endif
    #endif

    #endif

    #if ( mP_GARBAGE_COLLECTION != 0 )
        static gc _gc;
    #endif

    #if ( mP_ENABLE_STATIC_RECYCLE != 0 )
        static spool _spool;
    #endif

    private:
    #if ( mP_HEAP_SIZE > 0 )
        static memlnk_t*& initialize()
        {
        #if( mP_EXTERNAL_HEAP_INIT == 0 )

            static bool initialized = false;

            if( !initialized )
            {
                initialized = true;
                _head_p     = heapInitialize( heapMemory, mP_HEAP_SIZE );

            #if( mP_ENABLE_HEAP_ANALYSIS != 0 )
                CurrentUsedHeap = 0;
                CurrentFreeHeap = _head_p->size;    // NOT mP_HEAP_SIZE: heapInitialize()
                MaxUsedHeap     = 0;               // aligns the base up and rounds
                MinFreeHeap     = _head_p->size;   // the size down
            #if ( mP_ENABLE_STATIC_RECYCLE != 0 )
                CurrentPoolHeap = 0;
                MaxPoolHeap     = 0;
            #endif
            #endif

            #if ( mP_ENABLE_STATIC_RECYCLE != 0 )
                _spool._head_p = nullptr;
            #endif
            }

            return( _head_p );

        #else

            _head_p = heapInitialize( heapMemory, mP_HEAP_SIZE );

        #if( mP_ENABLE_HEAP_ANALYSIS != 0 )
            CurrentUsedHeap = 0;
            CurrentFreeHeap = _head_p->size;    // NOT mP_HEAP_SIZE: heapInitialize()
            MaxUsedHeap     = 0;               // aligns the base up and rounds
            MinFreeHeap     = _head_p->size;   // the size down
        #if ( mP_ENABLE_STATIC_RECYCLE != 0 )
            CurrentPoolHeap = 0;
            MaxPoolHeap     = 0;
        #endif
        #endif

        #if ( mP_ENABLE_STATIC_RECYCLE != 0 )
            _spool._head_p = nullptr;
        #endif

            return( _head_p );

        #endif
        }
    #endif

        mP_INLINE
        static void insertAfter( memlnk_t *aftr_p, memlnk_t *node_p, memlnk_t*& head_p )
        {

            if( aftr_p != nullptr )
            {
                node_p->next_p = aftr_p->next_p;
                aftr_p->next_p = node_p;
            }
            else
            {
                node_p->next_p = head_p;
                head_p         = node_p;
            }

        }

        mP_INLINE
        static void removeAfter( memlnk_t *aftr_p, memlnk_t*& head_p )
        {

            if( aftr_p != nullptr )
            {
                /*
                 * NOTE: aftr_p->next_p ist never nullptr here
                 */
                aftr_p->next_p = (aftr_p->next_p)->next_p;
            }
            else
            {
                /*
                 * NOTE: *head_p is never nullptr here
                 */
                head_p = head_p->next_p;
            }

        }

        #if ( ( mP_HEAP_SIZE > 0 ) && ( mP_EXTERNAL_HEAP_INIT != 0 ) )
        friend void microPlasma::HeapInit();
        #endif
};

/**
 * class inline functions/variables
 *******************************************************************************
 */
#if ( mP_GARBAGE_COLLECTION != 0 )
inline dll::list<heap::gc> heap::gc::gcs;

inline heap::gc heap::_gc = heap::gc( []     // no capture-default at namespace scope, and nothing to capture
{

    if( void *mem_p = heap::_gc.remove(); mem_p != nullptr )
    {
        __memfree( mem_p );
        return( true );
    }

    return( false );
}, mP_GARBAGE_COLLECTION );
#endif

#if ( mP_ENABLE_STATIC_RECYCLE != 0 )
    /*
     * _spool is __no_init / .noinit (matches heap::_head_p and
     * heap::heapMemory) so its state survives a soft-reset.
     * heap::initialize() resets _spool._head_p to nullptr explicitly.
     * gcc defines it in microPlasma.cpp, see the NOTE at heap::_head_p
     */
    #ifdef __ICCARM__
    inline __no_init heap::spool heap::_spool;
    #endif
#endif

/**
 * namespace end
 *******************************************************************************
 */
};  // namespace mC
};  // namespace microPlasma

#endif

