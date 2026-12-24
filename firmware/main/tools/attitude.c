/* SPDX-License-Identifier: GPL-3.0-only */
/* Replay validated MPU bursts from tools/imu.py on both attitude filters. */
#include "gy91/sensors.h"
#include "gyro.h"
#include "mahony.h"
#include "yaw.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

/* Local pipe from gyro_windows.py: three native Q16.16 bias codes, then MPU bursts.
 * Start both integrators and the gyro LPF at zero on the same evaluation interval. */
static int yaw_tail(GY91_t *imu)
{
    if (fread(imu->gyro_bias_dps, sizeof(q16_t), 3, stdin) != 3)
        return 1;
    YawCarry nominal = {0};
    int64_t application = 0, total = 0, peak = 0;
    uint8_t rx[15] = {0};
    size_t bytes;
    unsigned n = 0;
    while ((bytes = fread(rx + 1, 1, 14, stdin)))
    {
        if (bytes != 14 || !mpu_update(imu, rx))
            return 1;
        application += q16_mul(imu->gyr_dps[2], LOOP_DT_Q16);
        total += yaw_nominal_dt(&nominal, imu->gyr_dps[2]);
        int64_t magnitude = total < 0 ? -total : total;
        if (magnitude > peak)
            peak = magnitude;
        ++n;
    }
    if (!n || ferror(stdin) || (application - imu->yaw_deg) % (360LL * Q16_ONE))
        return 1;
    printf("%u %lld %lld %lld\n", n, (long long)application, (long long)total, (long long)peak);
    return 0;
}

int main(int argc, char **argv)
{
    GY91_t imu = {.accel = {{361, 5, 4008}, {65382, 65292, 65007}}};
    if (argc == 2 && !strcmp(argv[1], "--yaw-tail"))
        return yaw_tail(&imu);
    bool totals = argc > 1 && !strcmp(argv[1], "--yaw");
    if (totals)
    {
        ++argv;
        --argc;
    }
    bool legacy = argc == 2 && !strcmp(argv[1], "--legacy");
    if (argc != 1 && !legacy)
        return 2;
    Mahony m;
    mahony_reset(&m);
    uint8_t rx[15] = {0};
    int32_t acc[3] = {0}, gyro[3] = {0};
    int64_t raw_z = 0, filtered_z = 0, yaw = 0;
    YawCarry fixed = {0}, nominal = {0};
    int64_t fixed_total = 0, nominal_total = 0;
    unsigned n = 0;
    size_t bytes;
    while ((bytes = fread(rx + 1, 1, 14, stdin)))
    {
        if (bytes != 14)
            return 1;
        if (++n <= GYRO_CAL_SAMPLES)
        {
            int16_t a[3], g[3];
            mpu_decode(rx, a, g);
            for (unsigned i = 0; i < 3; ++i)
            {
                acc[i] += a[i];
                gyro[i] += g[i];
                if (n == GYRO_CAL_SAMPLES)
                {
                    /* Keep the pre-change rounding available only for paired replay. */
                    imu.gyro_bias_dps[i] =
                        legacy ? (gyro[i] >> 8) * GYRO_DPS_PER_COUNT_Q16 : gyro_bias_dps(gyro[i]);
                    imu.acc_g[i] = accel_correct(&imu.accel, i, acc[i] >> 8);
                }
            }
            if (n == GYRO_CAL_SAMPLES)
            {
                mpu_set_reference(&imu);
                yaw_reset(&fixed);
                yaw_reset(&nominal);
            }
            continue;
        }
        if (!mpu_update(&imu, rx) || !mahony_update(&m, imu.acc_g, imu.gyr_dps))
            return 1;
        if (totals)
        {
            /* Sum rates before multiplying by dt to isolate per-tick rounding. */
            raw_z += gyro_rate_dps(imu.raw_gyr[2], imu.gyro_bias_dps[2]);
            filtered_z += imu.gyr_dps[2];
            yaw += q16_mul(imu.gyr_dps[2], LOOP_DT_Q16);
            fixed_total += yaw_fixed_dt(&fixed, imu.gyr_dps[2]);
            nominal_total += yaw_nominal_dt(&nominal, imu.gyr_dps[2]);
            if ((yaw - imu.yaw_deg) % (360LL * Q16_ONE) ||
                (fixed_total - fixed.deg) % (360LL * Q16_ONE) ||
                (nominal_total - nominal.deg) % (360LL * Q16_ONE))
                return 1;
        }
        if (n % 500 == 0)
        {
            double w = m.q[0] / 65536., x = m.q[1] / 65536.;
            double y = m.q[2] / 65536., z = m.q[3] / 65536.;
            double deg = 180.0 / 3.141592653589793;
            double norm = w * w + x * x + y * y + z * z;
            double pitch = 2 * (w * y - z * x) / norm;
            printf("%u %.6f %.6f %.6f %.6f %.6f %.6f", n / 500, imu.roll_deg / 65536.,
                   imu.pitch_deg / 65536., imu.yaw_deg / 65536.,
                   deg * atan2(2 * (w * x + y * z), norm - 2 * (x * x + y * y)),
                   deg * asin(fmax(-1, fmin(1, pitch))),
                   deg * atan2(2 * (w * z + x * y), norm - 2 * (y * y + z * z)));
            if (totals)
                printf(" %.8f %.8f %.8f %.8f %.8f %.8f", raw_z * LOOP_DT_SEC / Q16_ONE,
                       filtered_z * LOOP_DT_SEC / Q16_ONE,
                       filtered_z * (double)LOOP_DT_Q16 / Q16_ONE / Q16_ONE, yaw / (double)Q16_ONE,
                       fixed_total / (double)Q16_ONE, nominal_total / (double)Q16_ONE);
            putchar('\n');
        }
    }
    return ferror(stdin) || n < 500;
}
