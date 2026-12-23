/* SPDX-License-Identifier: GPL-3.0-only */
#include "../tools/kalman.h"
#include <assert.h>
#include <math.h>

int main(void)
{
    Kalman k = {0};
    kalman_step(&k, 0, false, 42);
    assert(!k.ready);
    kalman_step(&k, 0, true, 42);
    assert(k.ready && k.x[0] == 42);
    for (unsigned i = 0; i < 500; ++i)
        kalman_step(&k, 80, false, 0);
    assert(fabs(k.x[0] - 82) < 1e-8 && fabs(k.x[1] - 80) < 1e-8);
    /* A stationary acceleration reading cannot distinguish constant velocity. */
    for (unsigned i = 0; i < 500; ++i)
        kalman_step(&k, 0, false, 0);
    assert(fabs(k.x[0] - 162) < 1e-8 && fabs(k.x[1] - 80) < 1e-8);
    k = (Kalman){0};
    for (unsigned i = 0; i < 300000; ++i)
    {
        kalman_step(&k, 1.5, i % 10 == 0, -40);
        for (unsigned j = 0; j < 3; ++j)
        {
            assert(k.p[j][j] > 0);
            for (unsigned l = 0; l < 3; ++l)
                assert(fabs(k.p[j][l] - k.p[l][j]) < 1e-8);
        }
    }
    assert(fabs(k.x[0] + 40) < 1e-6 && fabs(k.x[1]) < 1e-6 && fabs(k.x[2] - 1.5) < 1e-6);
}
