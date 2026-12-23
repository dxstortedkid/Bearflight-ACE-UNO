/* SPDX-License-Identifier: GPL-3.0-only */
#include "gy91.h"
#include "gy91/bus.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

/* D4/D8 bench capture, 2026-12-23. Repeat the short trace for calibration. */
static const char coeff[] = "906CCA6518FC059132D5D00B97147000F9FF8C3CF8C67017";
static const char *const mpu[] = {
    "FFFFFFF9111600AF000AFFEBFFFF", "FFFF0009112100B5000AFFEB0000", "00010005111900B2000CFFEA0000",
    "FFFBFFFC111C00A8000BFFEBFFFD", "FFFD0000112900AB000AFFEBFFFF", "FFF9FFFD111E00B0000BFFEBFFFD",
    "FFF90005112000B2000BFFEAFFFE", "00040000112600B5000BFFEBFFFD", "FFFCFFFF111A00AF000AFFEAFFFE",
    "FFFDFFFE111800AE000BFFE9FFFF", "FFF80005111600AA0009FFEAFFFD", "FFFF0008112400AD000AFFEAFFFF"};
static const char *const bmp[] = {"55A5607EA300", "55A5607EA300", "55A5607EA300", "55A5507EA380",
                                  "55A5507EA380", "55A5507EA380", "55A5507EA380", "55A5507EA380",
                                  "55A5507EA300", "55A5507EA300", "55A5607EA300", "55A5607EA300"};
static unsigned sample;
static bool absent, failed, motion, trim_failed;
static uint8_t config, ctrl;
static bool ignore_config;

void rc_rx_pump(void)
{
}
void gy91_bus_init(void)
{
}
void gy91_bus_fast(void)
{
}

bool gy91_transfer(uint32_t dev, const uint8_t *tx, uint8_t *rx, uint32_t len)
{
    if (!rx)
    {
        if (dev == DEV_BMP && tx[0] == 0x75 && !ctrl && !ignore_config)
            config = tx[1];
        if (dev == DEV_BMP && tx[0] == 0x74)
            ctrl = tx[1];
        return true;
    }
    if (failed || (trim_failed && dev == DEV_BMP && len == 25))
        return false;
    if (len == 2)
    {
        rx[1] = dev == DEV_MPU ? 0x70 : absent ? 0 : 0x58;
        if (dev == DEV_BMP && tx[0] == 0xf5)
            rx[1] = config;
        if (dev == DEV_BMP && tx[0] == 0xf4)
            rx[1] = ctrl;
        return true;
    }
    const char *hex = tx[0] == 0x88 ? coeff : dev == DEV_MPU ? mpu[sample % 12] : bmp[sample % 12];
    assert(strlen(hex) == 2 * (len - 1));
    for (unsigned i = 1; i < len; ++i)
        assert(sscanf(hex + 2 * (i - 1), "%2hhx", &rx[i]) == 1);
    if (motion && dev == DEV_MPU)
        rx[9] = 4;
    return true;
}

static void trace(const GY91_t *st)
{
    printf("%u %d %d %d %u %u %d %d %d %u %u", sample, st->roll_deg, st->pitch_deg, st->yaw_deg,
           st->base_pa_q8, st->press_pa_q8, st->temp_c_x100, st->alt_cm, st->vz_cms, st->spi_errors,
           st->consec_spi_err);
    for (unsigned i = 0; i < 3; i++)
        printf(" %d %d %d", st->gyro_bias_dps[i], st->acc_g[i], st->gyr_dps[i]);
    puts("");
}

int main(void)
{
    GY91_t st;
    ctrl = 0x53;
    config = 0x08;
    ignore_config = true;
    assert(gy91_init(&st) && !st.bmp_ok);
    ignore_config = false;
    assert(gy91_init(&st) && st.bmp_ok);
    assert(config == 0x10 && ctrl == 0x57);
    for (sample = 0; sample < 512; sample++)
    {
        motion = sample == 100;
        assert(gy91_cal_step_500hz(&st) == (sample == 511));
    }
    assert(st.cal_ok && st.base_pa_q8 == 26339483U);
    /* Accepted window sums: 2689, -5524, -429 counts over 256 samples. */
    assert(st.gyro_bias_dps[0] == 41974 && st.gyro_bias_dps[1] == -86226 &&
           st.gyro_bias_dps[2] == -6696);
    assert(st.roll_deg == 832 && st.pitch_deg == 2711 && st.yaw_deg == 0);
    trace(&st);
    for (sample = 0; sample < 1200; sample++)
    {
        assert(gy91_update_imu_500hz(&st));
        if (sample % 10 == 0)
            assert(gy91_update_baro_50hz(&st));
        if (sample == 600)
        {
            gy91_reset_zero(&st);
            assert(!st.vz_cms && !st.vz_q8 && !st.pressure_remainder && !st.alt_cm);
        }
        trace(&st);
    }
    assert(st.roll_deg == 757 && st.pitch_deg == 2384 && st.yaw_deg == -251);
    assert(st.press_pa_q8 == 26339478U && st.temp_c_x100 == 2293);
    failed = true;
    assert(!gy91_update_imu_500hz(&st) && !gy91_update_baro_50hz(&st));
    assert(st.spi_errors == 2 && st.consec_spi_err == 1);
    gy91_cal_start(&st);
    assert(!gy91_cal_step_500hz(&st));
    assert(!gy91_cal_step_500hz(&st));
    assert(gy91_cal_step_500hz(&st) && !st.cal_ok);
    failed = false;
    trim_failed = true;
    assert(gy91_init(&st) && !st.bmp_ok && st.spi_errors == 1);
    trim_failed = false;
    absent = true;
    assert(gy91_init(&st) && !st.bmp_ok && !gy91_update_baro_50hz(&st));
    for (sample = 0; sample < 256; ++sample)
        assert(gy91_cal_step_500hz(&st) == (sample == 255));
    assert(st.cal_ok && !st.base_pa_q8);
    assert(gy91_update_imu_500hz(&st));
    for (unsigned i = 1; i < 250; ++i)
        assert(gy91_update_imu_500hz(&st));
    assert(!gy91_update_imu_500hz(&st) && st.frozen_cnt == 250);
    ++sample;
    assert(gy91_update_imu_500hz(&st) && !st.consec_spi_err);
}
