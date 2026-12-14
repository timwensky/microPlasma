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
 * the smallest program with FreeRTOS, the counterpart of ../minimal.cpp: two
 * tasks and a semaphore between them, the configuration of the measurements
 * (FreeRTOSConfig.h, base). run.sh only builds it and reads the map - it is
 * never run
 *
 ******************************************************************************/
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

extern "C"
{
uint32_t SystemCoreClock = 120000000;
void SystemInit( void )       { }
void Fault_Handler( void )    { while( true ) { } }
void EXTI0_IRQHandler( void ) { }
void TIM7_IRQHandler( void )  { }
}

static SemaphoreHandle_t beat;

static void giver( void * )
{
    while( true )
    {
        vTaskDelay( 1 );
        xSemaphoreGive( beat );
    }
}

static void taker( void * )
{
    while( true )
    {
        xSemaphoreTake( beat, portMAX_DELAY );
    }
}

int main()
{
    beat = xSemaphoreCreateCounting( 0xFFFFFFFFu, 0 );

    xTaskCreate( giver, "giver", configMINIMAL_STACK_SIZE, nullptr, 31 - 10, nullptr );
    xTaskCreate( taker, "taker", configMINIMAL_STACK_SIZE, nullptr, 31 - 11, nullptr );

    vTaskStartScheduler();
}
