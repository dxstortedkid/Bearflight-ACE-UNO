/* SPDX-License-Identifier: GPL-3.0-only */
/* Host-only reference: height, speed and accelerometer bias in cm and seconds. */
#pragma once
#include <stdbool.h>

typedef struct
{
    double x[3], p[3][3];
    bool ready;
} Kalman;

static void kalman_step(Kalman *k, double acceleration, bool fresh, double height)
{
    const double dt = 0.002, half = dt * dt * 0.5;
    const double f[3][3] = {{1, dt, -half}, {0, 1, -dt}, {0, 0, 1}};
    const double b[3] = {half, dt, 0};
    if (!k->ready)
    {
        if (fresh)
            *k = (Kalman){
                .x = {height, 0, 0}, .p = {{100, 0, 0}, {0, 25, 0}, {0, 0, 9}}, .ready = true};
        return;
    }

    double a = acceleration - k->x[2];
    k->x[0] += k->x[1] * dt + a * half;
    k->x[1] += a * dt;
    /* P = F P F' + B var(a) B' + bias random walk. */
    double fp[3][3] = {0};
    for (unsigned i = 0; i < 3; ++i)
        for (unsigned j = 0; j < 3; ++j)
            for (unsigned l = 0; l < 3; ++l)
                fp[i][j] += f[i][l] * k->p[l][j];
    for (unsigned i = 0; i < 3; ++i)
        for (unsigned j = 0; j < 3; ++j)
        {
            k->p[i][j] = 900 * b[i] * b[j];
            for (unsigned l = 0; l < 3; ++l)
                k->p[i][j] += fp[i][l] * f[j][l];
        }
    k->p[2][2] += 0.01 * dt;
    if (!fresh)
        return;

    /* Direct barometric observation, H = [1 0 0], R = 100 cm². */
    double ph[3] = {k->p[0][0], k->p[1][0], k->p[2][0]};
    double variance = ph[0] + 100, innovation = height - k->x[0];
    for (unsigned i = 0; i < 3; ++i)
    {
        double gain = ph[i] / variance;
        k->x[i] += gain * innovation;
        for (unsigned j = 0; j < 3; ++j)
            k->p[i][j] -= gain * ph[j];
    }
}
