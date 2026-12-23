/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>

/* One MPU-6500 at +/-8 g, 2026-12-23. Values in hundredths of a count.
 * Convert to milli-g without floating point or overflowing a 32-bit product. */
static inline int32_t accel_mg(int16_t raw, unsigned axis)
{
    static const int32_t offset[] = {2254, 30, 25051};
    static const int32_t counts_per_g[] = {410566, 411129, 412934};
    int32_t delta = (int32_t)raw * 100 - offset[axis];
    int32_t scale = counts_per_g[axis];
    int32_t remainder = (delta % scale) * 1000;
    return (delta / scale) * 1000 + (remainder + (delta < 0 ? -scale / 2 : scale / 2)) / scale;
}
