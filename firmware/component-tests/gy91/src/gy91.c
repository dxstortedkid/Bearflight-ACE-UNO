/* SPDX-License-Identifier: GPL-3.0-only */
#include "gy91.h"

static bool write_reg(gy91_t *m, device_t dev, uint8_t reg, uint8_t value)
{
    return m->transfer(dev, reg, &value, 0, 1);
}

void gy91_probe(gy91_t *m)
{
    *m = (gy91_t){.transfer = m->transfer};
    uint8_t *imu = &m->id[MPU];
    uint8_t *baro = &m->id[BARO];
    /* Wake MPU and select +/- 2000 deg/s and +/- 8 g. */
    m->ready[MPU] = m->transfer(MPU, 0x75, 0, imu, 1) &&
                    (*imu == 0x70 || *imu == 0x71 || *imu == 0x73) &&
                    write_reg(m, MPU, 0x6B, 0x01) && write_reg(m, MPU, 0x1B, 0x18) &&
                    write_reg(m, MPU, 0x1C, 0x10);
    /* BMP280/BME280: normal mode, pressure and temperature oversampling x1. */
    m->ready[BARO] = m->transfer(BARO, 0xD0, 0, baro, 1) && (*baro == 0x58 || *baro == 0x60) &&
                     write_reg(m, BARO, 0xF4, 0x27);
}

static int16_t signed_word(const uint8_t *data)
{
    return (int16_t)((data[0] << 8) | data[1]);
}

bool gy91_sample(gy91_t *m, sample_t *sample)
{
    uint8_t raw[14];
    if (!m->ready[MPU] || !m->transfer(MPU, 0x3B, 0, raw, sizeof(raw)))
    {
        return false;
    }
    bool all_zero = true, all_ff = true;
    for (unsigned i = 0; i < sizeof(raw); ++i)
    {
        all_zero &= raw[i] == 0;
        all_ff &= raw[i] == 0xff;
    }
    for (int i = 0; i < 3; ++i)
    {
        sample->accel[i] = signed_word(raw + 2 * i);
        sample->gyro[i] = signed_word(raw + 8 + 2 * i);
    }
    return !all_zero && !all_ff;
}

static uint32_t adc20(const uint8_t *data)
{
    return (data[0] << 12) | (data[1] << 4) | (data[2] >> 4);
}

bool gy91_baro(gy91_t *m, uint32_t *pressure, uint32_t *temperature)
{
    uint8_t raw[6];
    if (!m->ready[BARO] || !m->transfer(BARO, 0xF7, 0, raw, sizeof(raw)))
    {
        return false;
    }
    *pressure = adc20(raw);
    *temperature = adc20(raw + 3);
    return *pressure != 0x80000 && *temperature != 0x80000 &&
           !(*pressure == *temperature && (*pressure == 0 || *pressure == 0xfffff));
}

bool gy91_calibrate(gy91_t *m, void (*delay_ms)(uint32_t))
{
    enum
    {
        SAMPLES = 256,
        MAX_SPREAD = 80,
        MAX_OFFSET = 328
    };
    int32_t sum[3] = {0};
    int16_t low[3] = {INT16_MAX, INT16_MAX, INT16_MAX};
    int16_t high[3] = {INT16_MIN, INT16_MIN, INT16_MIN};
    for (int n = 0; n < SAMPLES; ++n)
    {
        sample_t sample;
        delay_ms(4);
        if (!gy91_sample(m, &sample))
        {
            return false;
        }
        for (int i = 0; i < 3; ++i)
        {
            int16_t v = sample.gyro[i];
            low[i] = v < low[i] ? v : low[i];
            high[i] = v > high[i] ? v : high[i];
            if (high[i] - low[i] > MAX_SPREAD || v > MAX_OFFSET || v < -MAX_OFFSET)
            {
                return false;
            }
            sum[i] += v;
        }
    }
    for (int i = 0; i < 3; ++i)
    {
        m->bias[i] = sum[i] / SAMPLES;
    }
    return true;
}
