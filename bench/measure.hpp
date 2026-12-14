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
 * counting cycles, and what is done with them
 *
 *   bench::start()          switches the cycle counter of the core on
 *   bench::cycles()         reads it: DWT->CYCCNT
 *   bench::sample           minimum, mean and maximum of a measurement; the
 *                           cost of reading the counter twice is taken off
 *                           every value added
 *   bench::report()         prints the line of one measurement:
 *                             bench <name> n=<n> min=<c> mean=<c> max=<c> cycles <min> <mean> <max> ns
 *   bench::print()          collects a line of output, as printf()
 *   bench::flush()          writes what was collected, in one piece
 *
 * nothing is printed while a measurement runs: a group adds its values first
 * and prints them when it is done. printing is also where the watchdog of the
 * board is refreshed, if one runs.
 *
 * the output goes through the debugger (semihosting). on the board every
 * write stops the core until the debugger has fetched it, and that takes a
 * good part of a second - printf() writes a line in several pieces. so the
 * lines are collected and written once per group.
 *
 ******************************************************************************/
#ifndef __BENCH_MEASURE_HPP__
#define __BENCH_MEASURE_HPP__

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <LowLevelIOInterface.h>
#ifdef BENCH_FREERTOS
#include "stm32l4xx.h"          // the same measurements against FreeRTOS: no microPlasma there
#else
#include "microPlasma.hpp"
#endif

#ifndef BENCH_SIM
/*
 * what the board brings, board/stm32l4s5.cpp
 */
namespace board
{
    void setup( uint32_t mhz );
    void refresh();
}
#endif

namespace bench
{

/*
 * the number of runs of every measurement. the simulator checks only the
 * flow: fewer runs there keep run.sh sim within its time limit
 */
#ifdef BENCH_SIM
constexpr uint32_t RUNS = 50;
#else
constexpr uint32_t RUNS = 1000;
#endif

inline uint32_t cycles()
{
    return( DWT->CYCCNT );
}

/*
 * computes for n cycles: work that a measurement waits for
 */
inline void spin( uint32_t n )
{
    uint32_t t0 = cycles();

    while( cycles() - t0 < n )
    {
    }
}

/*
 * what reading the counter twice costs, taken off every value
 */
inline uint32_t& overhead()
{
    static uint32_t value = 0;

    return( value );
}

inline void start()
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT       = 0;
    DWT->CTRL        |= DWT_CTRL_CYCCNTENA_Msk;

    uint32_t least = UINT32_MAX;

    for( uint32_t i = 0; i < 100; ++i )
    {
        uint32_t t0 = cycles();
        uint32_t t1 = cycles();

        least = ( t1 - t0 < least ) ? t1 - t0 : least;
    }

    overhead() = least;
}

class sample
{
    public:
        void add( uint32_t value )
        {
            value = ( value > overhead() ) ? value - overhead() : 0;

            _min  = ( value < _min ) ? value : _min;
            _max  = ( value > _max ) ? value : _max;
            _sum += value;
            ++_n;
        }

        /*
         * takes the values of another sample in: two tasks measuring the same
         * thing each add to a sample of their own - a switch in the middle of
         * add() would lose values of a shared one
         */
        void merge( const sample& other )
        {
            _min  = ( other._min < _min ) ? other._min : _min;
            _max  = ( other._max > _max ) ? other._max : _max;
            _sum += other._sum;
            _n   += other._n;
        }

        uint32_t n()    const { return( _n ); }
        uint32_t min()  const { return( ( _n != 0 ) ? _min : 0 ); }
        uint32_t max()  const { return( _max ); }
        uint32_t mean() const { return( ( _n != 0 ) ? (uint32_t) ( _sum / _n ) : 0 ); }

    private:
        uint32_t _n   = 0;
        uint32_t _min = UINT32_MAX;
        uint32_t _max = 0;
        uint64_t _sum = 0;
};

inline uint32_t nanos( uint32_t cycles )
{
    return( (uint32_t) ( ( (uint64_t) cycles * 1000u ) / ( SystemCoreClock / 1000000u ) ) );
}

/*
 * the collected output. a line is at most LINE characters long; when the
 * rest of the buffer could not hold one more, it is written first
 */
constexpr size_t LINE = 160;

inline char   outBuffer[4096];
inline size_t outUsed = 0;

inline void flush()
{
    if( outUsed > 0 )
    {
        __write( _LLIO_STDOUT, (const unsigned char *) outBuffer, outUsed );     // what printf() ends in
        outUsed = 0;
    }
}

inline void print( const char *format, ... )
{
    if( ( sizeof( outBuffer ) - outUsed ) <= LINE )
    {
        flush();
    }

    va_list args;
    va_start( args, format );
    int n = std::vsnprintf( outBuffer + outUsed, LINE, format, args );
    va_end( args );

    if( n > 0 )
    {
        outUsed += ( n < (int) LINE ) ? (size_t) n : ( LINE - 1 );
    }
}

inline void report( const char *name, const sample& s )
{
#ifndef BENCH_SIM
    board::refresh();
#endif

    print( "bench %-28s n=%-5u min=%-6u mean=%-6u max=%-7u cycles %6u %6u %7u ns\n",
                 name, (unsigned) s.n(), (unsigned) s.min(), (unsigned) s.mean(), (unsigned) s.max(),
                 (unsigned) nanos( s.min() ), (unsigned) nanos( s.mean() ), (unsigned) nanos( s.max() ) );
}

/*
 * times what f does, RUNS times
 */
template<class F>
inline void time( sample& s, F&& f )
{
    for( uint32_t i = 0; i < RUNS; ++i )
    {
        uint32_t t0 = cycles();
        f();
        s.add( cycles() - t0 );
    }
}

/*
 * uses the FPU once. never inlined: inlined, the compiler may load the
 * constant into an FPU register at the start of the calling task, and then
 * every switch of that task saves the FPU registers - also in measurements
 * that are meant to be without them
 */
#pragma inline=never
static void fpu( volatile float& f )
{
    f = f * 1.0001f;
}

/*
 * a value that is not a duration, a size say
 */
inline void value( const char *name, uint32_t v, const char *unit )
{
#ifndef BENCH_SIM
    board::refresh();
#endif

    print( "bench %-28s %u %s\n", name, (unsigned) v, unit );
}

}   // namespace bench

#endif
