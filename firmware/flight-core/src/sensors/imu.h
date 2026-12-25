/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "mpu6500.h"
#include "observation.h"
#if CORE_CONFIG
#include "config/settings.h"
#endif

enum
{
    STALE_US = 3000,
    SILENCE_US = 50000,
    RETRY_US = 250000,
    IMU_SILENT = 0x2000,
    GYRO_SCALE = 64
};

typedef enum
{
    IMU_BUS,
    IMU_PROBE,
    IMU_SPI,
    IMU_WRITE,
    IMU_VERIFY,
    IMU_CONFIRM,
    IMU_STREAM
} ImuPhase;

typedef struct
{
    ImuPhase phase;
    uint32_t due;
    uint8_t index;
    ObservationGate gate;
    MpuSample sample;
    int32_t filtered[3]; /* Gyro counts with six fractional bits. */
    uint32_t dt;
    uint32_t reads, seeds, steps, expired, faults, configured, rejected, last_error;
#if CORE_CONFIG
    Settings settings;
#endif
} Imu;

typedef struct
{
    void (*start_bus)(void);
    MpuExchange exchange;
    uint32_t (*now)(void);
} ImuPort;

/* Supervise even on empty polls. Consume the sample event once in the same dispatch. */
void imu_supervise(Imu *imu, uint32_t now);
bool imu_poll(Imu *imu, const ImuPort *port, uint32_t sequence, uint32_t target, uint32_t period);
void imu_filter(Imu *imu);

static inline bool imu_valid(const Imu *imu)
{
    return imu->phase == IMU_STREAM && imu->gate.state == OBS_LIVE && imu->dt != 0;
}
