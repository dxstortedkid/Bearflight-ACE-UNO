/* SPDX-License-Identifier: GPL-3.0-only */
#include "vertical.h"

/* Taylor series over the bench range [-60, 60] degrees. */
static RAM_FUNC void sincos_deg(q16_t degrees, q16_t *s, q16_t *c)
{
    q16_t x = q16_mul(degrees, Q16_FROM_FLOAT(3.14159265)) / 180;
    q16_t x2 = q16_mul(x, x);
    q16_t sin_tail = Q16_ONE - x2 / 42;
    sin_tail = Q16_ONE - q16_mul(x2, sin_tail) / 20;
    *s = q16_mul(x, Q16_ONE - q16_mul(x2, sin_tail) / 6);
    q16_t cos_tail = Q16_ONE - x2 / 56;
    cos_tail = Q16_ONE - q16_mul(x2, cos_tail) / 30;
    cos_tail = Q16_ONE - q16_mul(x2, cos_tail) / 12;
    *c = Q16_ONE - q16_mul(x2, cos_tail) / 2;
}

static bool in_range(q16_t x, q16_t limit)
{
    return x >= -limit && x <= limit;
}

RAM_FUNC bool vertical_predict(Vertical *v, const q16_t a[3], q16_t roll, q16_t pitch)
{
    if (!in_range(roll, Q16_FROM_INT(60)) || !in_range(pitch, Q16_FROM_INT(60)) ||
        !in_range(a[0], Q16_FROM_INT(8)) || !in_range(a[1], Q16_FROM_INT(8)) ||
        !in_range(a[2], Q16_FROM_INT(8)))
    {
        *v = (Vertical){0};
        return false;
    }
    q16_t sr, cr, sp, cp;
    sincos_deg(roll, &sr, &cr);
    sincos_deg(pitch, &sp, &cp);
    q16_t up = q16_mul(cp, q16_mul(sr, a[1]) + q16_mul(cr, a[2])) - q16_mul(sp, a[0]);
    v->accel_cms2 = q16_mul(up - Q16_ONE, Q16_FROM_FLOAT(980.665));
    if (!v->valid)
        return true;
    if (++v->age_ticks > 125)
    {
        *v = (Vertical){0};
        return false;
    }
    q16_t dv = (v->accel_cms2 - v->bias_cms2) / 500;
    v->height_cm += (v->speed_cms + dv / 2) / 500;
    v->speed_cms += dv;
    if (!in_range(v->height_cm, Q16_FROM_INT(10000)) || !in_range(v->speed_cms, Q16_FROM_INT(1000)))
        *v = (Vertical){0};
    return v->valid;
}

RAM_FUNC void vertical_correct(Vertical *v, int32_t baro_cm)
{
    static const VerticalTuning baseline = {25, 50, 500, true};
    vertical_correct_with(v, baro_cm, &baseline);
}

RAM_FUNC void vertical_correct_with(Vertical *v, int32_t baro_cm, const VerticalTuning *tuning)
{
    if (baro_cm < -10000 || baro_cm > 10000)
    {
        *v = (Vertical){0};
        return;
    }
    q16_t height = Q16_FROM_INT(baro_cm);
    if (!v->valid)
    {
        v->height_cm = v->sensor_cm = v->filtered_cm = height;
        v->valid = true;
        return;
    }
    /* Approximate the lag of mode A (sensor IIR 16, software weight 1/16).
     * Compare like-filtered heights so an ascent does not immediately pull
     * the inertial estimate back toward the previous floor. */
    v->sensor_cm += (v->height_cm - v->sensor_cm) / 34;
    v->filtered_cm += (v->sensor_cm - v->filtered_cm) / 16;
    q16_t prediction = tuning->compensate_lag ? v->filtered_cm : v->height_cm;
    q16_t error = q16_clamp(height - prediction, -Q16_FROM_INT(100), Q16_FROM_INT(100));
    q16_t shift = error / tuning->height_div;
    v->height_cm += shift;
    v->sensor_cm += shift;
    v->filtered_cm += shift;
    v->speed_cms += error / tuning->speed_div;
    v->bias_cms2 =
        q16_clamp(v->bias_cms2 - error / tuning->bias_div, -Q16_FROM_INT(30), Q16_FROM_INT(30));
    v->age_ticks = 0;
}
