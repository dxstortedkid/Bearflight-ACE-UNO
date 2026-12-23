/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "gy91.h"
#include "tune_cfg.h"

/* ±8 g: 4096 counts/g, or 16 Q16.16 units per count. */
#define ACCEL_Q16_MULT 16L

/* SPI sample buffers include the byte clocked in during the register address. */
RAM_FUNC void mpu_decode(const uint8_t rx[15], int16_t acc[3], int16_t gyro[3]);
RAM_FUNC void apply_board_rot(int16_t v[3]);
RAM_FUNC bool imu_frame_is_bus_dead(const int16_t a[3], const int16_t g[3]);
RAM_FUNC void mpu_set_reference(GY91_t *st);
RAM_FUNC bool mpu_update(GY91_t *st, const uint8_t rx[15]);
RAM_FUNC bool calibration_sample(GY91_t *st, bool bus_ok, const uint8_t rx[15]);

/* Coefficients exclude the address byte. Zero pressure denotes a rejected sample. */
void bmp_load_coefficients(const uint8_t c[24]);
RAM_FUNC uint32_t bmp_decode(const uint8_t rx[7], int32_t *temp_x100);
RAM_FUNC void bmp_update(GY91_t *st, uint32_t raw_q8);
RAM_FUNC uint32_t gy91_read_pressure(GY91_t *st, bool count_errors);
