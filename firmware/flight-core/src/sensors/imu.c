/* SPDX-License-Identifier: GPL-3.0-only */
/** @author dxstortedkid */
#include "imu.h"

/* All waits start after the transfer. Each call does at most one transaction. */
static uint32_t setup(Imu *imu, const ImuPort *port, uint32_t sequence)
{
    if (port->now() - imu->due > INT32_MAX)
        return 0;
    uint32_t error = 0, wait = 0;
    uint8_t id;
    static const uint8_t settings[][2] = MPU_SETTINGS(0);
    switch (imu->phase)
    {
    case IMU_BUS:
        port->start_bus();
        imu->index = 0;
        imu->phase = IMU_PROBE;
        break;
    case IMU_PROBE:
        error = mpu_probe(port->exchange, &id);
        imu->phase = IMU_SPI;
        break;
    case IMU_SPI:
    {
        uint8_t spi[] = {0x6a, 0x10};
        error = port->exchange(spi, sizeof spi);
        wait = 1000;
        imu->phase = IMU_WRITE;
        break;
    }
    case IMU_WRITE:
    {
        const uint8_t *pair = settings[imu->index];
        uint8_t write[] = {pair[0], pair[1]};
        error = port->exchange(write, sizeof write);
        if (!imu->index)
            wait = 50000;
        imu->phase = IMU_VERIFY;
        break;
    }
    case IMU_VERIFY:
    {
        const uint8_t *pair = settings[imu->index];
        uint8_t read[] = {pair[0] | 0x80, 0};
        error = port->exchange(read, sizeof read);
        if (!error && read[1] != pair[1])
            error = MPU_CONFIG_ERROR | pair[0];
        if (++imu->index == sizeof settings / sizeof settings[0])
        {
            imu->phase = IMU_CONFIRM;
            wait = 50000;
        }
        else
            imu->phase = IMU_WRITE;
        break;
    }
    case IMU_CONFIRM:
        error = mpu_probe(port->exchange, &id);
        if (!error)
        {
            observation_reset(&imu->gate, sequence, port->now());
            ++imu->configured;
            imu->phase = IMU_STREAM;
        }
        break;
    case IMU_STREAM:
        break;
    }
    imu->due = port->now() + wait;
    return error;
}

static void invalidate(Imu *imu)
{
    imu->sample = (MpuSample){0};
    imu->dt = 0;
    for (unsigned i = 0; i < 3; ++i)
        imu->filtered[i] = 0;
}

void imu_supervise(Imu *imu, uint32_t now)
{
    if (imu->phase == IMU_STREAM && observation_expire(&imu->gate, now, STALE_US))
    {
        ++imu->expired;
        invalidate(imu);
    }
}

static bool accept(Imu *imu, Observation job, uint32_t now, uint32_t period,
                   const MpuSample *sample)
{
    uint32_t dt;
    ObservationResult result = observation_offer(&imu->gate, job, now, period, &dt);
    if (result != OBS_SEED && result != OBS_STEP)
    {
        ++imu->rejected;
        return false;
    }
    imu->sample = *sample;
    imu->dt = dt;
    return true;
}

void imu_filter(Imu *imu)
{
    uint32_t dt = imu->dt;
    if (!dt)
        ++imu->seeds;
    else
        ++imu->steps;
    /* One-pole bench smoother, tau = 2 ms. The Q8 weight is at most 256;
     * 65535 * 64 * 256 plus the rounding offset fits signed int32. */
    int32_t weight = (int32_t)((256U * dt + (dt + 2000U) / 2) / (dt + 2000U));
    for (unsigned i = 0; i < 3; ++i)
    {
        int32_t raw = imu->sample.gyro[i] * GYRO_SCALE;
        if (!dt)
            imu->filtered[i] = raw;
        else
        {
            int32_t change = (raw - imu->filtered[i]) * weight;
            imu->filtered[i] += (change + (change < 0 ? -128 : 128)) / 256;
        }
    }
}

bool imu_poll(Imu *imu, const ImuPort *port, uint32_t sequence, uint32_t target, uint32_t period)
{
    uint32_t error;
    if (imu->phase != IMU_STREAM)
        error = setup(imu, port, sequence);
    else
    {
        MpuSample sample;
        error = mpu_sample(port->exchange, &sample);
        Observation job = {sequence, target, port->now()};
        imu_supervise(imu, job.completed);
        if (!error)
        {
            ++imu->reads;
            if (sample.status && accept(imu, job, port->now(), period, &sample))
                return true;
            if (job.completed - imu->gate.last >= SILENCE_US)
                error = IMU_SILENT;
        }
    }
    if (error)
    {
        invalidate(imu);
        observation_fault(&imu->gate, sequence);
        ++imu->faults;
        imu->last_error = error;
        imu->phase = IMU_BUS;
        imu->due = port->now() + RETRY_US;
    }
    return false;
}
