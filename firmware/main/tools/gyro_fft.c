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

/* Optional host comparison: one or two normalized transposed direct form II sections. */
typedef struct
{
    double coeff[5], state[3][2];
} Section;

static double cascade(Section *sections, int count, unsigned axis, double x)
{
    for (int i = 0; i < count; ++i)
    {
        const double *c = sections[i].coeff;
        double *s = sections[i].state[axis];
        double y = c[0] * x + s[0];
        s[0] = c[1] * x - c[3] * y + s[1];
        s[1] = c[2] * x - c[4] * y;
        x = y;
    }
    return x;
}

static int replay(fftw_plan plan, int compare)
{
    Section sections[2] = {0};
    int32_t count = 0;
    if (compare)
    {
        if (fread(&count, sizeof(count), 1, stdin) != 1 || count < 1 || count > 2)
            return 1;
        for (int i = 0; i < count; ++i)
            if (fread(sections[i].coeff, sizeof(sections[i].coeff), 1, stdin) != 1)
                return 1;
    }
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
        for (unsigned i = 0; i < 3; ++i)
        {
            double x = gyro_rate_dps(imu.raw_gyr[i], imu.gyro_bias_dps[i]) / (double)Q16_ONE;
            rates[i][used] = x;
            rates[i + 3][used] =
                count ? cascade(sections, count, i, x) : imu.gyr_dps[i] / (double)Q16_ONE;
        }
        if (n <= HOP || ++used < SIZE)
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

int main(int argc, char **argv)
{
    if (argc != 1 && (argc != 2 || strcmp(argv[1], "--cascade")))
        return 2;
    fftw_plan plan = fftw_plan_dft_r2c_1d(SIZE, input, output, FFTW_ESTIMATE);
    if (!plan)
        return 1;
    int status = replay(plan, argc == 2);
    fftw_destroy_plan(plan);
    return status;
}
