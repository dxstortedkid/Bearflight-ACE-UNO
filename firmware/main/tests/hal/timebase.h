/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>

/* Only for host replay. No simulated measurements of execution time. */
static inline void delay_us(uint32_t us)
{
    (void)us;
}
static inline uint32_t time_us(void)
{
    return 0;
}
