/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef struct
{
    uint32_t tau_us, yaw_deg;
} Settings;

static inline Settings settings_defaults(void)
{
    return (Settings){.tau_us = 2000, .yaw_deg = 0};
}

static inline bool settings_valid(Settings v)
{
    return v.tau_us <= 10000 && v.yaw_deg <= 270 && v.yaw_deg % 90 == 0;
}

static inline bool settings_equal(Settings a, Settings b)
{
    return a.tau_us == b.tau_us && a.yaw_deg == b.yaw_deg;
}
