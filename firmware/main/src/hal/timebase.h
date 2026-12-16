/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "compiler.h"
#include "mik32_regs.h"

/* SCR1 counts microseconds after board_init(). Both counters wrap at 32 bits. */
FORCE_INLINE uint32_t time_us(void)
{
    return SCR1_MTIME;
}

FORCE_INLINE uint32_t cpu_cycles(void)
{
    uint32_t count;
    __asm__ volatile("csrr %0, mcycle" : "=r"(count));
    return count;
}

static inline void delay_us(uint32_t us)
{
    uint32_t start = time_us();
    while (time_us() - start < us)
    {
    }
}
