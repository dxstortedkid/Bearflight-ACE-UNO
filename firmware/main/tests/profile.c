/* SPDX-License-Identifier: GPL-3.0-only */
#include "profile.h"
#include <assert.h>

int main(void)
{
    TickProfile p = {0};
    uint32_t start = UINT32_MAX - 100U;
    profile_record(&p, start, start + 200U, start + 2000U);
    assert(p.samples == 1 && p.min_work == 200 && p.max_work == 200 && !p.min_period);
    start += 2001U;
    profile_record(&p, start, start + 1999U, start + 1999U);
    assert(p.min_period == 2001 && p.max_period == 2001 && !p.late);
    start += 1999U;
    profile_record(&p, start, start + 2001U, start + 2000U);
    assert(p.samples == 3 && p.total_work == 4200 && p.late == 1);
    assert(p.min_period == 1999 && p.max_period == 2001);
    assert(p.min_work == 200 && p.max_work == 2001);
}
