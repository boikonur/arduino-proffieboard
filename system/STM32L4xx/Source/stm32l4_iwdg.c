/*
 * Copyright (c) 2017 Thomas Roell.  All rights reserved.
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to
 * deal with the Software without restriction, including without limitation the
 * rights to use, copy, modify, merge, publish, distribute, sublicense, and/or
 * sell copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 *  1. Redistributions of source code must retain the above copyright notice,
 *     this list of conditions and the following disclaimers.
 *  2. Redistributions in binary form must reproduce the above copyright
 *     notice, this list of conditions and the following disclaimers in the
 *     documentation and/or other materials provided with the distribution.
 *  3. Neither the name of Thomas Roell, nor the names of its contributors
 *     may be used to endorse or promote products derived from this Software
 *     without specific prior written permission.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.  IN NO EVENT SHALL THE
 * CONTRIBUTORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
 * FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS
 * WITH THE SOFTWARE.
 */

#include "stm32l4_iwdg.h"

static enum { IWDG_OFF, IWDG_MANUAL, IWDG_AUTO } iwdg_mode;

static bool stm32l4_iwdg_wait_ready(void)
{
    /* A status load, test, decrement and branch take multiple cycles.
     * Scale the guard with HCLK. SysTick may be masked by the caller.
     */
    uint32_t polls = SystemCoreClock / 64;

    while (IWDG->SR & (IWDG_SR_WVU | IWDG_SR_RVU | IWDG_SR_PVU))
    {
        if (!polls--)
        {
            return false;
        }
    }

    return true;
}

int stm32l4_iwdg_enable(uint32_t timeout)
{
    uint32_t prescaler = 0, ticks, primask;

    if (timeout < 1)
    {
        timeout = 1;
    }
    else if (timeout > 32000)
    {
        timeout = 32000;
    }

    /* Nominal 32 kHz LSI, starting at /4. RLR encodes ticks minus one.
     * Round up at each division so a partial tick never shortens the delay.
     */
    ticks = timeout * 8;
    while (ticks > IWDG_RLR_RL + 1)
    {
        prescaler++;
        ticks = (ticks + 1) / 2;
    }

    /* Start the LSI before polling. On the L452 the update flags can
     * remain set at reset until the watchdog clock is running.
     */
    iwdg_mode = IWDG_MANUAL;
    IWDG->KR = 0xCCCC;
    if (!stm32l4_iwdg_wait_ready())
    {
        return -1;
    }

    /* A refresh also locks the configuration registers. Protect just the
     * key and register writes, leaving interrupts alone during both waits.
     */
    primask = __get_PRIMASK();
    __disable_irq();
    IWDG->KR = 0x5555;
    IWDG->PR = prescaler;
    IWDG->RLR = ticks - 1;
    IWDG->KR = 0;  /* Lock even if synchronization fails. */
    __set_PRIMASK(primask);

    if (!stm32l4_iwdg_wait_ready())
    {
        return -1;
    }

    stm32l4_iwdg_reset();
    return 0;
}

bool stm32l4_iwdg_active(void)
{
    return iwdg_mode != IWDG_OFF;
}

void stm32l4_iwdg_auto_enable(uint32_t timeout)
{
    if (!stm32l4_iwdg_active() && stm32l4_iwdg_enable(timeout) == 0)
    {
        iwdg_mode = IWDG_AUTO;
    }
}

void stm32l4_iwdg_auto_reset(void)
{
    if (iwdg_mode == IWDG_AUTO)
    {
        stm32l4_iwdg_reset();
    }
}
