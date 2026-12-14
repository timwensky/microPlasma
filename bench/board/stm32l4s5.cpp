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
 * what the measurements need of an STM32L4S5 or STM32L4R5 - nothing of the
 * board around it
 *
 *   board::setup( mhz )   called first in main(): the vector table, the
 *                         watchdog, the clock
 *   board::refresh()      refreshes the watchdog - between two measurements
 *   SystemCoreClock       the clock the kernel derives its tick from
 *   Fault_Handler()       prints FAULT and ends the run
 *
 * the vector table: the kernel takes its stack pointer from the first entry
 * of the table VTOR points at, and every exception goes through that table.
 * after reset VTOR is 0, and what address 0 shows depends on the boot pin and
 * the option bytes - with BFB2 set it is the system bootloader. so VTOR is set
 * to the table of the image.
 *
 * the watchdog: a board may have its independent watchdog started in
 * hardware (option byte IWDG_SW = 0). it then runs from reset and would end
 * the run after half a second. it is stretched to its longest, 4096 * 256 at
 * 32 kHz, about 32 s, and refresh() restarts it after every measurement. a
 * watchdog started by software cannot run yet: without the option nothing
 * is done.
 *
 * the clock: 120 MHz or 80 MHz from the MSI (4 MHz after reset) through the
 * PLL, no crystal needed. at 120 MHz the core runs in range 1 boost mode with
 * 5 wait states, at 80 MHz in range 1 normal mode with 3. the ART accelerator
 * is on: instruction cache, data cache, prefetch. the steps to boost mode
 * follow the reference manual of the STM32L4+: divide the AHB clock by 2,
 * leave normal mode, raise the wait states, switch to the PLL, wait at least
 * 1 us, undivide.
 *
 ******************************************************************************/
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include "stm32l4xx.h"

extern "C"
{

uint32_t SystemCoreClock = 4000000;

void SystemInit( void )
{
}

void Fault_Handler( void )
{
    std::printf( "FAULT\n" );
    std::_Exit( 3 );
}

}   // extern "C"

#pragma section = ".intvec"

namespace board
{

static void vectors()
{
    SCB->VTOR = (uint32_t) __section_begin( ".intvec" );
    __DSB();
}

static void watchdog()
{
    if( ( FLASH->OPTR & FLASH_OPTR_IWDG_SW ) == 0 )
    {
        IWDG->KR  = 0x5555u;                                        // unlock PR and RLR
        IWDG->PR  = IWDG_PR_PR;                                     // / 256
        IWDG->RLR = IWDG_RLR_RL;                                    // 4096

        while( IWDG->SR != 0 )                                      // until the watchdog has taken both
        {
        }

        IWDG->KR  = 0xAAAAu;
    }
}

static void clock( uint32_t mhz )
{
    const bool     boost   = ( mhz > 80 );
    const uint32_t pllN    = ( mhz * 2 ) / 4;                       // VCO = 4 MHz * N, SYSCLK = VCO / 2
    const uint32_t latency = boost ? FLASH_ACR_LATENCY_5WS : FLASH_ACR_LATENCY_3WS;

    RCC->APB1ENR1 |= RCC_APB1ENR1_PWREN;
    (void) RCC->APB1ENR1;

    if( boost )
    {
        RCC->CFGR = ( RCC->CFGR & ~RCC_CFGR_HPRE ) | RCC_CFGR_HPRE_DIV2;
        PWR->CR5 &= ~PWR_CR5_R1MODE;
    }

    FLASH->ACR = ( FLASH->ACR & ~FLASH_ACR_LATENCY ) | latency;

    while( ( FLASH->ACR & FLASH_ACR_LATENCY ) != latency )
    {
    }

    RCC->PLLCFGR = RCC_PLLCFGR_PLLSRC_MSI                    // MSI, 4 MHz
                 | ( 0u   << RCC_PLLCFGR_PLLM_Pos )          // / 1
                 | ( pllN << RCC_PLLCFGR_PLLN_Pos )          // * N
                 | ( 0u   << RCC_PLLCFGR_PLLR_Pos )          // / 2
                 | RCC_PLLCFGR_PLLREN;
    RCC->CR |= RCC_CR_PLLON;

    while( ( RCC->CR & RCC_CR_PLLRDY ) == 0 )
    {
    }

    RCC->CFGR = ( RCC->CFGR & ~RCC_CFGR_SW ) | RCC_CFGR_SW_PLL;

    while( ( RCC->CFGR & RCC_CFGR_SWS ) != RCC_CFGR_SWS_PLL )
    {
    }

    if( boost )
    {
        for( volatile uint32_t i = 0; i < 200; ++i )            // at least 1 us at 60 MHz
        {
        }

        RCC->CFGR = ( RCC->CFGR & ~RCC_CFGR_HPRE ) | RCC_CFGR_HPRE_DIV1;
    }

    FLASH->ACR |= FLASH_ACR_ICEN | FLASH_ACR_DCEN | FLASH_ACR_PRFTEN;

    SystemCoreClock = mhz * 1000000u;
}

void setup( uint32_t mhz )
{
    vectors();
    watchdog();
    clock( mhz );
}

void refresh()
{
    IWDG->KR = 0xAAAAu;                                             // does nothing to a watchdog that does not run
}

}   // namespace board
