/* SPDX-License-Identifier: GPL-3.0-only */
#include "sensors.h"
#include "gyro.h"
#include "rc.h"

_Static_assert(GYRO_CAL_SAMPLES == 256, "Accel averaging and BMP sum bounds require 256 samples");

static struct
{
    uint16_t sample;
    uint8_t bus_fail_cnt;
    int32_t sa[3];
    int32_t sg[3];
    int16_t gmin[3];
    int16_t gmax[3];
    int16_t last_g[3];
    uint32_t sum_p; /* <= 64 * 120000 * 256 = 1.97e9 < 2^32 */
    uint32_t cnt_p;
} s_cal;

RAM_FUNC static void cal_reset_window(void)
{
    s_cal.sample = 0U;
    s_cal.sum_p = 0U;
    s_cal.cnt_p = 0U;
    for (int k = 0; k < 3; k++)
    {
        s_cal.sa[k] = 0;
        s_cal.sg[k] = 0;
        s_cal.gmin[k] = 32767;
        s_cal.gmax[k] = -32768;
    }
}

void gy91_cal_start(GY91_t *st)
{
    st->cal_ok = false;
    st->cal_done = false;
    s_cal.bus_fail_cnt = 0U;
    cal_reset_window();
}

RAM_FUNC bool calibration_sample(GY91_t *st, bool bus_ok, const uint8_t rx[15])
{
    int16_t a[3], g[3];
    mpu_decode(rx, a, g);
    if (!bus_ok || imu_frame_is_bus_dead(a, g))
    {
        st->spi_errors++;
        if (++s_cal.bus_fail_cnt >= 3U)
        {
            st->cal_ok = false;
            st->cal_done = true;
            return true;
        }
        cal_reset_window();
        return false;
    }

    s_cal.bus_fail_cnt = 0U;
    s_cal.last_g[0] = g[0];
    s_cal.last_g[1] = g[1];
    s_cal.last_g[2] = g[2];
    apply_board_rot(a);
    apply_board_rot(g);

    for (int k = 0; k < 3; k++)
    {
        s_cal.sa[k] += a[k];
        s_cal.sg[k] += g[k];
        if (g[k] < s_cal.gmin[k])
            s_cal.gmin[k] = g[k];
        if (g[k] > s_cal.gmax[k])
            s_cal.gmax[k] = g[k];
    }

    if (((s_cal.sample & 3U) == 0U) && st->bmp_ok)
    {
        uint32_t pressure = gy91_read_pressure(st, false);
        if (pressure)
        {
            s_cal.sum_p += pressure;
            ++s_cal.cnt_p;
        }
    }
    if (++s_cal.sample < GYRO_CAL_SAMPLES)
        return false;

    /* Restart a moving window and wait for 256 stable samples. */
    for (int k = 0; k < 3; k++)
    {
        if (((int32_t)s_cal.gmax[k] - (int32_t)s_cal.gmin[k]) > IMU_CAL_MAX_SPREAD)
        {
            cal_reset_window();
            return false;
        }
    }

    for (int k = 0; k < 3; k++)
    {
        st->gyro_bias_dps[k] = gyro_bias_dps(s_cal.sg[k]);
        st->gyr_dps[k] = 0;
        st->acc_g[k] = accel_correct(&st->accel, k, s_cal.sa[k] >> 8);
        st->prev_raw_gyr[k] = s_cal.last_g[k];
    }
    mpu_set_reference(st);
    if (s_cal.cnt_p > 0U)
    {
        rc_rx_pump();
        st->press_pa_q8 = s_cal.sum_p / s_cal.cnt_p;
        st->press_pa = (st->press_pa_q8 + 128U) >> 8U;
    }
    gy91_reset_zero(st);
    st->consec_spi_err = 0U;
    st->frozen_cnt = 0U;
    st->cal_ok = true;
    st->cal_done = true;
    return true;
}
