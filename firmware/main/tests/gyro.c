/* SPDX-License-Identifier: GPL-3.0-only */
#include "gyro.h"
#include <assert.h>
#include <stdlib.h>

int main(void)
{
    /* Check every possible sum of 256 signed MPU codes against exact bounds. */
    for (int32_t sum = -8388608; sum <= 8388352; ++sum)
    {
        q16_t bias = gyro_bias_dps(sum);
        int64_t error = (int64_t)bias * 256 - (int64_t)sum * 3996;
        assert(llabs(error) <= 128);
        if (llabs(error) == 128)
            assert((sum > 0) == (error > 0));
    }

    /* The calibrated mean can be at the opposite rail to a later sample. */
    assert(gyro_rate_dps(INT16_MIN, gyro_bias_dps(INT16_MAX * 256)) == -65535 * 3996);
    assert(gyro_rate_dps(INT16_MAX, gyro_bias_dps(INT16_MIN * 256)) == 65535 * 3996);
    for (int raw = INT16_MIN; raw <= INT16_MAX; ++raw)
        assert(gyro_rate_dps(raw, gyro_bias_dps(raw * 256)) == 0);

    /* A half-count offset must cancel equally in both directions. */
    assert(gyro_bias_dps(128) == 1998 && gyro_bias_dps(-128) == -1998);
    assert(gyro_rate_dps(-2, gyro_bias_dps(-384)) == -1998);
    assert(gyro_rate_dps(-1, gyro_bias_dps(-384)) == 1998);
}
