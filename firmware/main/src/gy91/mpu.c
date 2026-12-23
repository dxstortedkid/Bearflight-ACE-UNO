/* SPDX-License-Identifier: GPL-3.0-only */
#include "sensors.h"
#include "rc.h"

#define GYRO_LSB_Q16 (3996L)

FORCE_INLINE q16_t wrap_deg_180(q16_t deg)
{
    while (deg > Q16_FROM_INT(180))
        deg -= Q16_FROM_INT(360);
    while (deg <= Q16_FROM_INT(-180))
        deg += Q16_FROM_INT(360);
    return deg;
}

RAM_FUNC static q16_t fast_atan2_deg_q16(q16_t y, q16_t x)
{
    if (x == 0 && y == 0)
        return 0;
    uint32_t ay = (uint32_t)((y < 0) ? -y : y);
    uint32_t ax = (uint32_t)((x < 0) ? -x : x);
    while ((ay | ax) > 0x7FFFUL)
    {
        ay >>= 1U;
        ax >>= 1U;
    }

    q16_t r, angle;
    if (ax >= ay)
    {
        r = (q16_t)((ay << 16U) / ax);
        angle =
            q16_mul(Q16_FROM_INT(45), r) + q16_mul(Q16_FROM_FLOAT(15.6), q16_mul(r, Q16_ONE - r));
    }
    else
    {
        r = (q16_t)((ax << 16U) / ay);
        angle = Q16_FROM_INT(90) - (q16_mul(Q16_FROM_INT(45), r) +
                                    q16_mul(Q16_FROM_FLOAT(15.6), q16_mul(r, Q16_ONE - r)));
    }
    if (x < 0)
        angle = Q16_FROM_INT(180) - angle;
    return (y < 0) ? -angle : angle;
}

RAM_FUNC static q16_t fast_hypot_q16(q16_t a, q16_t b)
{
    int32_t a8 = a >> 8, b8 = b >> 8;
    uint32_t sum = (uint32_t)(a8 * a8 + b8 * b8);
    uint32_t res = 0U, bit = 1UL << 30U;
    while (bit > sum)
        bit >>= 2U;
    while (bit != 0U)
    {
        if (sum >= res + bit)
        {
            sum -= res + bit;
            res = (res >> 1U) + bit;
        }
        else
        {
            res >>= 1U;
        }
        bit >>= 2U;
    }
    return (q16_t)(res << 8U);
}

RAM_FUNC void apply_board_rot(int16_t v[3])
{
    int16_t x = v[0], y = v[1], z = v[2];
#if CFG_IMU_FLIP_180
    y = (int16_t)(-y);
    z = (int16_t)(-z);
#endif
#if CFG_IMU_YAW_ROT_DEG == 90
    v[0] = (int16_t)(-y);
    v[1] = x;
    v[2] = z;
#elif CFG_IMU_YAW_ROT_DEG == 180
    v[0] = (int16_t)(-x);
    v[1] = (int16_t)(-y);
    v[2] = z;
#elif CFG_IMU_YAW_ROT_DEG == 270
    v[0] = y;
    v[1] = (int16_t)(-x);
    v[2] = z;
#else
    v[0] = x;
    v[1] = y;
    v[2] = z;
#endif
}

RAM_FUNC bool imu_frame_is_bus_dead(const int16_t a[3], const int16_t g[3])
{
    bool all_zero = (a[0] == 0 && a[1] == 0 && a[2] == 0 && g[0] == 0 && g[1] == 0 && g[2] == 0);
    bool all_ff =
        (a[0] == -1 && a[1] == -1 && a[2] == -1 && g[0] == -1 && g[1] == -1 && g[2] == -1);
    return (all_zero || all_ff);
}

RAM_FUNC void mpu_decode(const uint8_t rx[15], int16_t a[3], int16_t g[3])
{
    for (unsigned i = 0; i < 3; i++)
    {
        a[i] = (int16_t)(((uint16_t)rx[1 + 2 * i] << 8) | rx[2 + 2 * i]);
        g[i] = (int16_t)(((uint16_t)rx[9 + 2 * i] << 8) | rx[10 + 2 * i]);
    }
}

RAM_FUNC void mpu_set_reference(GY91_t *st)
{
    st->roll_deg = wrap_deg_180(fast_atan2_deg_q16(st->acc_g[1], st->acc_g[2]) - IMU_TRIM_ROLL_Q16);
    st->pitch_deg =
        wrap_deg_180(fast_atan2_deg_q16(-st->acc_g[0], fast_hypot_q16(st->acc_g[1], st->acc_g[2])) -
                     IMU_TRIM_PITCH_Q16);
    st->yaw_deg = 0;
}
RAM_FUNC bool mpu_update(GY91_t *st, const uint8_t rx[15])
{
    int16_t a[3], g[3];
    mpu_decode(rx, a, g);
    if (imu_frame_is_bus_dead(a, g))
    {
        st->spi_errors++;
        if (st->consec_spi_err < 0xFFFFU)
            st->consec_spi_err++;
        return false;
    }
    if (g[0] == st->prev_raw_gyr[0] && g[1] == st->prev_raw_gyr[1] && g[2] == st->prev_raw_gyr[2])
    {
        if (st->frozen_cnt < 0xFFFFU)
            st->frozen_cnt++;
        if (st->frozen_cnt >= 250U)
        {
            if (st->consec_spi_err < 0xFFFFU)
                st->consec_spi_err++;
            return false;
        }
    }
    else
    {
        st->frozen_cnt = 0U;
        st->prev_raw_gyr[0] = g[0];
        st->prev_raw_gyr[1] = g[1];
        st->prev_raw_gyr[2] = g[2];
    }

    st->consec_spi_err = 0U;
    apply_board_rot(a);
    apply_board_rot(g);

    for (int i = 0; i < 3; i++)
    {
        st->raw_acc[i] = a[i];
        st->raw_gyr[i] = g[i];
        q16_t gi = (q16_t)(g[i] - st->gyro_bias[i]) * GYRO_LSB_Q16;
        q16_t ai = accel_correct(&st->accel, i, a[i]);
        st->gyr_dps[i] += q16_mul(IMU_LPF_ALPHA_Q16, gi - st->gyr_dps[i]);
        st->acc_g[i] += q16_mul(IMU_LPF_ALPHA_Q16, ai - st->acc_g[i]);
    }

    st->roll_deg = wrap_deg_180(st->roll_deg + q16_mul(st->gyr_dps[0], LOOP_DT_Q16));
    st->pitch_deg = wrap_deg_180(st->pitch_deg + q16_mul(st->gyr_dps[1], LOOP_DT_Q16));
    st->yaw_deg = wrap_deg_180(st->yaw_deg + q16_mul(st->gyr_dps[2], LOOP_DT_Q16));

    rc_rx_pump();
    q16_t yz = fast_hypot_q16(st->acc_g[1], st->acc_g[2]);
    q16_t acc_pitch = fast_atan2_deg_q16(-st->acc_g[0], yz) - IMU_TRIM_PITCH_Q16;
    st->pitch_deg = wrap_deg_180(st->pitch_deg +
                                 q16_mul(COMP_GAMMA_Q16, wrap_deg_180(acc_pitch - st->pitch_deg)));
    rc_rx_pump();
    if (yz > GIMBAL_YZ_MIN_Q16)
    {
        q16_t acc_roll = fast_atan2_deg_q16(st->acc_g[1], st->acc_g[2]) - IMU_TRIM_ROLL_Q16;
        st->roll_deg = wrap_deg_180(st->roll_deg +
                                    q16_mul(COMP_GAMMA_Q16, wrap_deg_180(acc_roll - st->roll_deg)));
    }

    return true;
}
