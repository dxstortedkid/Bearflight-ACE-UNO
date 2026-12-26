/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>

void timer_start(uint32_t origin);
uint32_t timer_tick(void);
uint32_t timer_now(void);
