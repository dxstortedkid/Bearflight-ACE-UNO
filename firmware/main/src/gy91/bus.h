/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "compiler.h"
#include <stdbool.h>
#include <stdint.h>

enum
{
    DEV_MPU,
    DEV_BMP
};

void gy91_bus_init(void);
void gy91_bus_fast(void);
RAM_FUNC bool gy91_transfer(uint32_t dev, const uint8_t *tx, uint8_t *rx, uint32_t len);
