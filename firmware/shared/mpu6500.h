/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>

/* Register map RM-MPU-6500A-00 rev. 2.1, SPI MSB-first transactions. */
typedef uint32_t (*MpuExchange)(uint8_t *bytes, unsigned count);
enum
{
    MPU_ID_ERROR = 0x400,
    MPU_CONFIG_ERROR = 0x800,
    MPU_STATUS_ERROR = 0x1000,
    MPU_WHO_AM_I = 0x75,
    MPU_ID = 0x70
};

static inline uint32_t mpu_probe(MpuExchange transfer, uint8_t *identity)
{
    uint8_t frame[] = {0x80 | MPU_WHO_AM_I, 0};
    uint32_t error = transfer(frame, sizeof frame);
    if (error)
        return error;
    *identity = frame[1];
    return *identity == MPU_ID ? 0 : MPU_ID_ERROR;
}

/* Keep the original lab initializer and allow static storage in the continuous build. */
// clang-format off
#define MPU_SETTINGS(divider) {                                  \
    {0x6b, 1}, /* Awake, automatic clock selection. */             \
    {0x6c, 0}, /* All axes enabled. */                            \
    {0x38, 0}, /* No external interrupt pin required. */          \
    {0x37, 0}, /* Read INT_STATUS to clear. */                    \
    {0x23, 0}, /* FIFO inputs off. */                             \
    {0x1b, 0}, /* 250 dps, FCHOICE_B = 0. */                     \
    {0x1c, 0}, /* 2 g. */                                        \
    {0x1d, 2}, /* Accelerometer DLPF. */                         \
    {0x1a, 2}, /* Gyro DLPF, 1 kHz internal sample rate. */       \
    {0x19, (divider)},                                           \
}
// clang-format on

/* Configure volatile registers only after checking identity. The interface
 * reset in USER_CTRL is self-clearing; verify the persistent fields below. */
static inline uint32_t mpu_configure(MpuExchange transfer, void (*wait_us)(uint32_t),
                                     uint8_t divider, uint8_t *identity)
{
    uint32_t error = mpu_probe(transfer, identity);
    if (error)
        return error;
    uint8_t spi_only[] = {0x6a, 0x10};
    error = transfer(spi_only, 2);
    if (error)
        return error;
    wait_us(1000);
    const uint8_t settings[][2] = MPU_SETTINGS(divider);
    for (unsigned i = 0; i < sizeof settings / sizeof settings[0]; ++i)
    {
        uint8_t frame[] = {settings[i][0], settings[i][1]};
        error = transfer(frame, 2);
        if (error)
            return error;
        if (i == 0)
            wait_us(50000);
        frame[0] = settings[i][0] | 0x80;
        frame[1] = 0;
        error = transfer(frame, 2);
        if (error)
            return error;
        if (frame[1] != settings[i][1])
            return MPU_CONFIG_ERROR | settings[i][0];
    }
    wait_us(50000);
    return mpu_probe(transfer, identity);
}

typedef struct
{
    int16_t accel[3], gyro[3];
    uint8_t status;
} MpuSample;

static inline int16_t mpu_axis(const uint8_t *p)
{
    int32_t raw = ((int32_t)p[0] << 8) | p[1];
    return (int16_t)(raw >= 32768 ? raw - 65536 : raw);
}

static inline uint32_t mpu_sample(MpuExchange transfer, MpuSample *out)
{
    uint8_t frame[16] = {0x80 | 0x3a};
    out->status = 0;
    uint32_t error = transfer(frame, sizeof frame);
    if (error)
        return error;
    /* No DMP, FIFO, FSYNC or motion interrupt in this configuration.
     * A high MISO line also sets bit zero; reject unexpected status bits. */
    if (frame[1] & 0xfeU)
        return MPU_STATUS_ERROR | frame[1];
    out->status = frame[1];
    if (out->status & 1U)
        for (unsigned i = 0; i < 3; ++i)
        {
            out->accel[i] = mpu_axis(frame + 2 + 2 * i);
            out->gyro[i] = mpu_axis(frame + 10 + 2 * i);
        }
    return 0;
}
