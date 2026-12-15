/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef enum
{
    MPU,
    BARO
} device_t;

/** Register transfer: a null output buffer selects a read. */
typedef bool (*transfer_t)(device_t device, uint8_t reg, const uint8_t *output, uint8_t *input,
                           unsigned length);
typedef struct
{
    transfer_t transfer;
    uint8_t id[2];
    bool ready[2];
    int16_t bias[3];
} gy91_t;

typedef struct
{
    int16_t accel[3];
    int16_t gyro[3];
} sample_t;

/** Probe independently and clear previous offsets. */
void gy91_probe(gy91_t *module);
/** Read signed counts in the sensor's native axis order. */
bool gy91_sample(gy91_t *module, sample_t *sample);
/** Read uncompensated pressure and temperature ADC counts. */
bool gy91_baro(gy91_t *module, uint32_t *pressure, uint32_t *temperature);
/** Estimate stationary gyro offsets in counts. Keep previous offsets on failure. */
bool gy91_calibrate(gy91_t *module, void (*delay_ms)(uint32_t));
