/* SPDX-License-Identifier: GPL-3.0-only */
/* Read BFV1 on stdin. Verify the original estimator before scoring alternatives. */
#include "vertical/record.h"
#include "kalman.h"
#include <stdio.h>

#if __BYTE_ORDER__ != __ORDER_LITTLE_ENDIAN__
#error "BFV1 replay requires little-endian integers"
#endif

static const VerticalTuning candidates[] = {
    {25, 50, 500, false},
    {50, 200, 2500, true},
    {50, 200, 2500, false},
};
enum
{
    COUNT = sizeof(candidates) / sizeof(candidates[0])
};

static int fail(unsigned n, const char *why)
{
    fprintf(stderr, "Record %u: %s\n", n, why);
    return 1;
}

int main(void)
{
    Vertical states[COUNT + 1] = {0};
    Kalman kalman = {0};
    VerticalRecord r;
    unsigned n = 0, previous = 0, peak = 0, min_dt = UINT32_MAX, max_dt = 0, baro = 0;
    unsigned next_baro = 0;
    size_t bytes;
    while ((bytes = fread(&r, 1, sizeof(r), stdin)) != 0)
    {
        if (bytes != sizeof(r) || r.magic[0] != 'B' || r.magic[1] != 'F' || r.version != 1 ||
            r.crc != record_crc(&r))
            return fail(n, "bad framing or CRC");
        if (r.sequence != n)
            return fail(n, "sequence gap or restart");
        if (r.flags & TIMING_FAULT)
            return fail(n, "scheduler deadline missed");
        if (!(r.flags & IMU_OK))
            return fail(n, "missing IMU sample");
        if (n)
        {
            uint32_t dt = r.start_us - previous;
            if (!dt || dt >= 4000)
                return fail(n, "timestamp discontinuity");
            if (dt < min_dt)
                min_dt = dt;
            if (dt > max_dt)
                max_dt = dt;
        }
        previous = r.start_us;
        peak = r.peak_us;
        bool fresh = r.flags & BARO_OK;
        if (!baro && n >= 10)
            return fail(n, "barometer unavailable at startup");
        if (baro && fresh != (n == next_baro))
            return fail(n, "unexpected barometer cadence");
        if (fresh)
        {
            next_baro = n + 10;
            ++baro;
        }
        for (unsigned j = 0; j <= COUNT; ++j)
        {
            Vertical *v = &states[j];
            bool ok = vertical_predict(v, r.acc_g, r.roll_deg, r.pitch_deg);
            if (ok && fresh)
            {
                if (j == 0)
                    vertical_correct(v, r.baro_cm);
                else
                    vertical_correct_with(v, r.baro_cm, &candidates[j - 1]);
            }
        }
        if (states[0].valid != !!(r.flags & ESTIMATE_VALID) || states[0].height_cm != r.height_cm ||
            states[0].speed_cms != r.speed_cms)
            return fail(n, "board and replay disagree");
        if (!states[0].valid && baro)
            return fail(n, "estimate lost after initialization");
        kalman_step(&kalman, states[0].accel_cms2 / 65536., fresh, r.baro_cm);
        if (fresh)
        {
            printf("%u %d %d %d", n, r.baro_cm, r.baro_cms, states[0].accel_cms2);
            for (unsigned j = 0; j <= COUNT; ++j)
            {
                if (!states[j].valid)
                    return fail(n, "invalid candidate");
                printf(" %d %d", states[j].height_cm, states[j].speed_cms);
            }
            printf(" %.0f %.0f\n", kalman.x[0] * 65536., kalman.x[1] * 65536.);
        }
        ++n;
    }
    if (ferror(stdin) || n < 10 || !baro)
        return fail(n, "incomplete recording");
    fprintf(stderr, "%u ticks identical, %u barometer reads, period %u..%u us, peak %u us\n", n,
            baro, min_dt, max_dt, peak);
    return 0;
}
