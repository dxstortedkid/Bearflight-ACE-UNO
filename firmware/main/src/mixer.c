/* SPDX-License-Identifier: GPL-3.0-only */
#include "ctrl.h"

_Static_assert(ESC_MOTORS == 4, "Quad-X requires four motor channels");

#if MIX_DESAT_ENABLED
/* Shift all channels together. If the requested span cannot fit, center it
 * before clipping so that both ends share the loss of authority. */
static q16_t common_shift(const q16_t motor[4])
{
    const q16_t lo = Q16_FROM_INT(ESC_US_IDLE), hi = Q16_FROM_INT(ESC_US_MAX_LIMIT);
    q16_t min = motor[0], max = motor[0];
    for (unsigned i = 1; i < ESC_MOTORS; ++i)
    {
        if (motor[i] < min)
            min = motor[i];
        if (motor[i] > max)
            max = motor[i];
    }
    if (max - min > hi - lo)
        return ((lo + hi) >> 1) - ((min + max) >> 1);
    if (max > hi)
        return hi - max;
    if (min < lo)
        return lo - min;
    return 0;
}
#endif

RAM_FUNC void ctrl_mix_quadx(bool armed, uint16_t thr_us, q16_t roll, q16_t pitch, q16_t yaw,
                             uint16_t out[ESC_MOTORS])
{
    if (!armed)
    {
        for (unsigned i = 0; i < ESC_MOTORS; ++i)
            out[i] = ESC_US_STOP;
        return;
    }
    q16_t t = Q16_FROM_INT(q16_clamp(thr_us, ESC_US_IDLE, ESC_US_MAX_PILOT));
    q16_t motor[4] = {
        t + MIX_M1_P * pitch + MIX_M1_R * roll + MIX_M1_Y * yaw,
        t + MIX_M2_P * pitch + MIX_M2_R * roll + MIX_M2_Y * yaw,
        t + MIX_M3_P * pitch + MIX_M3_R * roll + MIX_M3_Y * yaw,
        t + MIX_M4_P * pitch + MIX_M4_R * roll + MIX_M4_Y * yaw,
    };
    q16_t shift = 0;
#if MIX_DESAT_ENABLED
    shift = common_shift(motor);
#endif
    for (unsigned i = 0; i < ESC_MOTORS; ++i)
        out[i] = (uint16_t)q16_clamp(Q16_TO_INT(motor[i] + shift), ESC_US_IDLE, ESC_US_MAX_LIMIT);
}
