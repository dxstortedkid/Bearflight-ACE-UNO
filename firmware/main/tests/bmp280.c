/* SPDX-License-Identifier: GPL-3.0-only */
#include "gy91/sensors.h"
#include <assert.h>
#include <stdio.h>

void rc_rx_pump(void)
{
}

static void load(const char *hex)
{
    uint8_t trim[24];
    for (unsigned i = 0; i < sizeof(trim); ++i)
        assert(sscanf(hex + 2 * i, "%2hhx", &trim[i]) == 1);
    assert(bmp_load_coefficients(trim));
}

static uint32_t decode(unsigned p, unsigned t, int32_t *temp)
{
    const uint8_t rx[] = {0, p >> 12, p >> 4, p << 4, t >> 12, t >> 4, t << 4};
    return bmp_decode(rx, temp);
}

/* Independent double evaluation with the bench module's factory trim. */
static double reference(double p, double t)
{
    double dt = t / 131072 - 27792.0 / 8192;
    double fine = (t / 16384 - 27792.0 / 1024) * 26058 - dt * dt * 1000;
    double x = fine / 2 - 64000;
    double offset = (-7 * x * x / 32768 + 224 * x) / 4 + 5271.0 * 65536;
    double gain = (1 + (3024 * x * x / 524288 - 10958 * x) / 524288 / 32768) * 37125;
    double y = (1048576 - p - offset / 4096) * 6250 / gain;
    return y + (6000 * y * y / 2147483648.0 - 14600 * y / 32768 + 15500) / 16;
}

static void filters(void)
{
    GY91_t up = {0}, down = {0};
    uint32_t base = 100000 * 256;
    bmp_update(&up, base);
    bmp_update(&down, base);
    assert(up.base_pa_q8 == base && !up.alt_cm && !up.vz_cms);
    for (unsigned i = 0; i < 500; ++i)
    {
        bmp_update(&up, base - 10 * 256);
        bmp_update(&down, base + 10 * 256);
        assert(up.alt_cm == -down.alt_cm && up.vz_cms == -down.vz_cms);
        if (!i)
            assert(up.vz_cms > 0);
    }
    assert(up.alt_cm == 84 && !up.vz_cms && up.press_pa_q8 == base - 10 * 256);
}

int main(void)
{
    int32_t temp = 0;
    assert(!bmp_load_coefficients((uint8_t[24]){0}));
    assert(!decode(415148, 519888, &temp));
    /* Bosch BMP280 data sheet, example ADC values and trim. */
    load("706B436718FC7D8E43D6D00B270B8C00F9FF8C3CF8C67017");
    assert(decode(415148, 519888, &temp) == 25767233 && temp == 2508);
    assert(!decode(0x80000, 519888, &temp) && !decode(415148, 0x80000, &temp));
    assert(!decode(0, 0, &temp) && !decode(0xfffff, 0xfffff, &temp) && temp == 2508);
    load("906CCA6518FC059132D5D00B97147000F9FF8C3CF8C67017");
    assert(decode(350806, 518704, &temp) == 26339418 && temp == 2293);
    unsigned cases = 0;
    for (unsigned t = 330000; t <= 700000; t += 2000)
        for (unsigned p = 300000; p < 850000; p += 2000)
        {
            double ref = reference(p, t);
            if (ref < 30100 || ref > 109900)
                continue;
            double error = decode(p, t, &temp) / 256.0 - ref;
            assert(error > -0.08 && error < 0.08);
            ++cases;
        }
    assert(cases == 43515);
    filters();
}
