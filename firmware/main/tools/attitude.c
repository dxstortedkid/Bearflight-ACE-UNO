/* SPDX-License-Identifier: GPL-3.0-only */
/* Replay validated MPU bursts from tools/imu.py on both attitude filters. */
#include "gy91/sensors.h"
#include "mahony.h"
#include <math.h>
#include <stdio.h>

int main(void)
{
    GY91_t imu = {.accel = {{361, 5, 4008}, {65382, 65292, 65007}}};
    Mahony m;
    mahony_reset(&m);
    uint8_t rx[15] = {0};
    int32_t acc[3] = {0}, gyro[3] = {0};
    unsigned n = 0;
    size_t bytes;
    while ((bytes = fread(rx + 1, 1, 14, stdin)))
    {
        if (bytes != 14)
            return 1;
        if (++n <= 256)
        {
            int16_t a[3], g[3];
            mpu_decode(rx, a, g);
            for (unsigned i = 0; i < 3; ++i)
            {
                acc[i] += a[i];
                gyro[i] += g[i];
                if (n == 256)
                {
                    imu.gyro_bias[i] = gyro[i] >> 8;
                    imu.acc_g[i] = accel_correct(&imu.accel, i, acc[i] >> 8);
                }
            }
            if (n == 256)
                mpu_set_reference(&imu);
            continue;
        }
        if (!mpu_update(&imu, rx) || !mahony_update(&m, imu.acc_g, imu.gyr_dps))
            return 1;
        if (n % 500 == 0)
        {
            double w = m.q[0] / 65536., x = m.q[1] / 65536.;
            double y = m.q[2] / 65536., z = m.q[3] / 65536.;
            double deg = 180.0 / 3.141592653589793;
            double norm = w * w + x * x + y * y + z * z;
            double pitch = 2 * (w * y - z * x) / norm;
            printf("%u %.6f %.6f %.6f %.6f %.6f %.6f\n", n / 500, imu.roll_deg / 65536.,
                   imu.pitch_deg / 65536., imu.yaw_deg / 65536.,
                   deg * atan2(2 * (w * x + y * z), norm - 2 * (x * x + y * y)),
                   deg * asin(fmax(-1, fmin(1, pitch))),
                   deg * atan2(2 * (w * z + x * y), norm - 2 * (y * y + z * z)));
        }
    }
    return ferror(stdin) || n < 500;
}
