/* SPDX-License-Identifier: GPL-3.0-only */
/* Reduced rotational plant. All plant parameters are hypothetical. */
#include "rate_trial.h"
#include <math.h>
#include <stdio.h>

#ifndef PLANT_SUBSTEPS
#define PLANT_SUBSTEPS 1
#endif
_Static_assert(PLANT_SUBSTEPS > 0, "A tick must contain a plant step");
_Static_assert(SAFE_MAX_CONSEC_SPI_ERR == 10, "Revisit the nine missed updates");

typedef struct
{
    double motor[4], rate[3];
    q16_t gyro[3];
} Plant;

static void advance(Plant *p, const uint16_t command[4], double gain, double lag, double load)
{
    const double dt = 1.0 / (LOOP_FREQ_HZ * PLANT_SUBSTEPS);
    const double alpha = 1 - exp(-dt / lag);
    for (int j = 0; j < 4; ++j)
        p->motor[j] += alpha * (command[j] - p->motor[j]);
    /* Physical sign convention fixed independently of the controller matrix.
     * Ixx = Iyy, Izz = 2 Ixx. Rates in deg/s, coupling uses rad/s. */
    const double *m = p->motor;
    double roll = (-m[0] - m[1] + m[2] + m[3]) / 4;
    double pitch = (m[0] - m[1] + m[2] - m[3]) / 4;
    double yaw = (m[0] - m[1] - m[2] + m[3]) / 4;
    double x = p->rate[0], y = p->rate[1], z = p->rate[2];
    double wz = z * CFG_TWO_PI / 360;
    p->rate[0] += dt * (gain * (roll - load) - 1.5 * x - y * wz);
    p->rate[1] += dt * (gain * (pitch - load) - 1.5 * y + x * wz);
    p->rate[2] += dt * (gain * yaw / 2 - 1.5 * z);
}

static void sample(Plant *p)
{
    for (int i = 0; i < 3; ++i)
    {
        long count = lround(p->rate[i] * 16.4);
        assert(count >= INT16_MIN && count <= INT16_MAX);
        q16_t raw = gyro_rate_dps((int16_t)count, 0);
        p->gyro[i] += q16_mul(IMU_LPF_ALPHA_Q16, raw - p->gyro[i]);
    }
}

enum Scenario
{
    REVERSAL,
    HELD,
    OVERLOAD,
    STALE
};

static void run(enum Scenario scenario, unsigned mode, double gain, double lag)
{
    Plant p = {0};
    Trial t;
    trial_reset(&t);
    q16_t target[3] = {0};
    const int release = scenario == OVERLOAD ? 200 : 600;
    double tracking = 0, recovery = 0, peak_i = 0, peak_d = 0;
    int clipped = 0, blocked = 0, relaxed = 0;
    for (int n = -250; n < release + 500; ++n)
    {
        double load = 0;
        if (n >= 0 && n < release)
        {
            if (scenario == REVERSAL || scenario == STALE)
                target[0] = Q16_FROM_INT(n < 300 ? 120 : -120);
            else if (scenario == HELD)
            {
                /* Hold the most recent synthetic 7 ms frame until the next poll. */
                double phase = CFG_TWO_PI * 2 * (n * 2 / 7) * 0.007;
                target[0] = (q16_t)lround(120 * Q16_ONE * sin(phase));
                target[1] = (q16_t)lround(60 * Q16_ONE * sin(2 * phase));
                target[2] = (q16_t)lround(40 * Q16_ONE * sin(phase));
            }
            else
                load = 310;
        }
        else
            target[0] = target[1] = target[2] = 0;

        uint16_t command[4];
        trial_step(&t, mode, true, 1500, target, p.gyro, command);
        if (n >= 0)
        {
            for (int i = 0; i < 3; ++i)
            {
                double e = (double)target[i] / Q16_ONE - p.rate[i];
                if (n < release)
                    tracking += e * e;
                else
                    recovery += e * e;
                peak_i = fmax(peak_i, (double)q16_abs(t.integral[i].value) / Q16_ONE);
            }
            clipped += t.clipped;
            blocked += t.blocked != 0;
            relaxed += t.relaxed != 0;
            if (n >= 300 && n < 350 && (scenario == REVERSAL || scenario == STALE))
                peak_d = fmax(peak_d, 6.0 * q16_abs(t.reference.roll.d_filt) / Q16_ONE);
        }
        for (int k = 0; k < PLANT_SUBSTEPS; ++k)
            advance(&p, command, gain, lag, load);
        /* Missing reads at control ticks 300..308 leave the gyro PT1 unchanged. */
        if (scenario != STALE || n + 1 < 300 || n + 1 > 308)
            sample(&p);
    }
    printf("%d %2u %2.0f %2.0f  %9.4f %9.4f %9.4f %4d %4d %4d %9.4f\n", scenario, mode, gain,
           lag * 1000, sqrt(tracking / release), sqrt(recovery / 500), peak_i, clipped, blocked,
           relaxed, peak_d);
}

int main(void)
{
    const unsigned modes[] = {0,
                              CARRY,
                              CARRY | ANTI_WINDUP,
                              CARRY | FEEDFORWARD,
                              CARRY | RELAX,
                              CARRY | ANTI_WINDUP | FEEDFORWARD | RELAX};
    puts("scenario mode gain lag_ms tracking recovery peak_I clipped blocked relaxed reversal_D");
    for (int s = REVERSAL; s <= STALE; ++s)
        for (int g = 6; g <= 24; g *= 2)
            for (int lag = 10; lag <= 40; lag *= 2)
                for (unsigned m = 0; m < sizeof(modes) / sizeof(*modes); ++m)
                    run((enum Scenario)s, modes[m], g, lag / 1000.0);
}
