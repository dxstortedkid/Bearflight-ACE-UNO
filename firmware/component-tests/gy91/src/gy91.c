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
    m->trim_valid = m->ready[BARO] && m->transfer(BARO, 0x88, 0, m->trim, sizeof(m->trim));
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

static uint16_t le16(const uint8_t *p)
{
    return p[0] | (p[1] << 8);
}

bool gy91_compensate(const gy91_t *m, uint32_t raw_p, uint32_t raw_t, int32_t *pa, int32_t *centi_c)
{
    /* Bosch BMP280 data sheet, section 3.11.3. Only T1 and P1 are unsigned. */
    const uint8_t *c = m->trim;
    const int64_t t1 = le16(c), p1 = le16(c + 6);
    if (!m->trim_valid || !t1 || !p1 || t1 == UINT16_MAX || p1 == UINT16_MAX)
    {
        return false;
    }
    const int16_t t2 = le16(c + 2), t3 = le16(c + 4);
    const int16_t p2 = le16(c + 8), p3 = le16(c + 10), p4 = le16(c + 12);
    const int16_t p5 = le16(c + 14), p6 = le16(c + 16), p7 = le16(c + 18);
    const int16_t p8 = le16(c + 20), p9 = le16(c + 22);
    int64_t dt = (raw_t >> 4) - t1;
    int64_t fine = ((((raw_t >> 3) - 2 * t1) * t2) >> 11) + ((((dt * dt) >> 12) * t3) >> 14);
    int64_t temp = (fine * 5 + 128) >> 8;
    if (temp < -4000 || temp > 8500)
    {
        return false;
    }

    int64_t x = fine - 128000;
    int64_t offset = x * x * p6 + x * p5 * 131072 + (int64_t)p4 * (1LL << 35);
    int64_t gain = ((x * x * p3) >> 8) + x * p2 * 4096;
    gain = (p1 << 14) + ((gain * p1) >> 33);
    if (gain <= 0)
    {
        return false;
    }
    int64_t p = (((1048576LL - raw_p) * (1LL << 31) - offset) * 3125) / gain;
    /* Reject corrupt trim data before the quadratic correction. */
    if (p < 0 || p > (200000LL << 16))
    {
        return false;
    }
    int64_t correction = (p9 * (p >> 13) * (p >> 13) >> 25) + ((p8 * p) >> 19);
    int64_t q8 = ((p + correction) >> 8) + p7 * 16;
    *pa = (q8 + 128) >> 8;
    *centi_c = temp;
    return true;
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
