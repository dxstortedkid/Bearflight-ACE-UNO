/* SPDX-License-Identifier: GPL-3.0-only */
/* Host only. Read validated MPU bursts and emit unscaled one-sided FFTs. */
#include "gy91/sensors.h"
#include "gyro.h"
#include <fftw3.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

enum
{
    HOP = 2 * LOOP_FREQ_HZ,
    SIZE = 2 * HOP,
    BINS = SIZE / 2 + 1
};
static double rates[6][SIZE], hann[SIZE], input[SIZE];
static fftw_complex output[BINS];

static int replay(fftw_plan plan)
{
    GY91_t imu = {.accel = {{361, 5, 4008}, {65382, 65292, 65007}}};
    int32_t header[] = {LOOP_FREQ_HZ, SIZE, IMU_LPF_ALPHA_Q16};
    if (fwrite(header, sizeof(header), 1, stdout) != 1)
        return 1;
    for (unsigned i = 0; i < SIZE; ++i)
        hann[i] = 0.5 - 0.5 * cos(CFG_TWO_PI * i / SIZE);

    uint8_t rx[15] = {0};
    int32_t sum[3] = {0};
    unsigned n = 0, used = 0;
    size_t bytes;
    while ((bytes = fread(rx + 1, 1, 14, stdin)))
    {
        if (bytes != 14)
            return 1;
        if (++n <= GYRO_CAL_SAMPLES)
        {
            int16_t acc[3], gyro[3];
            mpu_decode(rx, acc, gyro);
            apply_board_rot(gyro);
            for (unsigned i = 0; i < 3; ++i)
            {
                sum[i] += gyro[i];
                if (n == GYRO_CAL_SAMPLES)
                    imu.gyro_bias_dps[i] = gyro_bias_dps(sum[i]);
            }
            continue;
        }
        if (!mpu_update(&imu, rx))
            return 1;
        if (n <= HOP)
            continue; /* Keep filter history, omit startup from the spectra. */
        for (unsigned i = 0; i < 3; ++i)
        {
            rates[i][used] = gyro_rate_dps(imu.raw_gyr[i], imu.gyro_bias_dps[i]) / (double)Q16_ONE;
            rates[i + 3][used] = imu.gyr_dps[i] / (double)Q16_ONE;
        }
        if (++used < SIZE)
            continue;
        for (unsigned axis = 0; axis < 6; ++axis)
        {
            double *x = rates[axis], mean = 0;
            for (unsigned i = 0; i < SIZE; ++i)
                mean += x[i];
            mean /= SIZE;
            for (unsigned i = 0; i < SIZE; ++i)
                input[i] = (x[i] - mean) * hann[i];
            fftw_execute(plan);
            if (fwrite(output, sizeof(output), 1, stdout) != 1)
                return 1;
            memcpy(x, x + HOP, HOP * sizeof(*x));
        }
        used = HOP;
    }
    return ferror(stdin) || n < HOP + SIZE || fflush(stdout) != 0;
}

int main(void)
{
    fftw_plan plan = fftw_plan_dft_r2c_1d(SIZE, input, output, FFTW_ESTIMATE);
    if (!plan)
        return 1;
    int status = replay(plan);
    fftw_destroy_plan(plan);
    return status;
}
