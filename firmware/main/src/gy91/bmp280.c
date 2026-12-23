/* SPDX-License-Identifier: GPL-3.0-only */
#include "sensors.h"
#include "rc.h"

static struct
{
    uint16_t T1, P1;
    int16_t T2, T3, P2, P3, P4, P5, P6, P7, P8, P9;
} s_bmp;

bool bmp_load_coefficients(const uint8_t c[24])
{
    s_bmp.T1 = (uint16_t)(((uint16_t)c[1] << 8U) | c[0]);
    s_bmp.T2 = (int16_t)(((uint16_t)c[3] << 8U) | c[2]);
    s_bmp.T3 = (int16_t)(((uint16_t)c[5] << 8U) | c[4]);
    s_bmp.P1 = (uint16_t)(((uint16_t)c[7] << 8U) | c[6]);
    s_bmp.P2 = (int16_t)(((uint16_t)c[9] << 8U) | c[8]);
    s_bmp.P3 = (int16_t)(((uint16_t)c[11] << 8U) | c[10]);
    s_bmp.P4 = (int16_t)(((uint16_t)c[13] << 8U) | c[12]);
    s_bmp.P5 = (int16_t)(((uint16_t)c[15] << 8U) | c[14]);
    s_bmp.P6 = (int16_t)(((uint16_t)c[17] << 8U) | c[16]);
    s_bmp.P7 = (int16_t)(((uint16_t)c[19] << 8U) | c[18]);
    s_bmp.P8 = (int16_t)(((uint16_t)c[21] << 8U) | c[20]);
    s_bmp.P9 = (int16_t)(((uint16_t)c[23] << 8U) | c[22]);
    return s_bmp.T1 && s_bmp.T1 != UINT16_MAX && s_bmp.P1 && s_bmp.P1 != UINT16_MAX;
}

/* BMP280 data sheet 3.11.3. Keep fractional gain until the Q24.8 result.
 * Split the constant term out of the gain product to bound intermediates. */
RAM_FUNC static uint32_t bmp_calc_q8(int32_t adc_T, int32_t adc_P, int32_t *temp_x100)
{
    int64_t dt = (adc_T >> 4) - s_bmp.T1;
    int64_t fine =
        (((adc_T >> 3) - 2LL * s_bmp.T1) * s_bmp.T2 >> 11) + (((dt * dt >> 12) * s_bmp.T3) >> 14);
    int32_t temp = (fine * 5 + 128) >> 8;
    if (temp < -4000 || temp > 8500)
        return 0;

    int64_t x = fine - 128000;
    int64_t offset = x * x * s_bmp.P6 + x * s_bmp.P5 * 131072 + (1LL << 35) * s_bmp.P4;
    int64_t gain = ((x * x * s_bmp.P3) >> 8) + x * s_bmp.P2 * 4096;
    gain = 16384LL * s_bmp.P1 + ((gain * s_bmp.P1) >> 33);
    int64_t delta = (1048576LL - adc_P) * (1LL << 31) - offset;
    if (gain <= 0 || delta <= 0 || delta > INT64_MAX / 3125)
        return 0;
    rc_rx_pump();
    int64_t p = delta * 3125 / gain;
    rc_rx_pump();
    if (p > (200000LL << 16))
        return 0;
    int64_t correction = (s_bmp.P9 * (p >> 13) * (p >> 13) >> 25) + ((s_bmp.P8 * p) >> 19);
    int64_t q8 = ((p + correction) >> 8) + s_bmp.P7 * 16;
    if (q8 < 30000 * 256 || q8 > 110000 * 256)
        return 0;
    *temp_x100 = temp;
    return (uint32_t)q8;
}

RAM_FUNC uint32_t bmp_decode(const uint8_t rx[7], int32_t *temp_x100)
{
    int32_t adc_P =
        (int32_t)((((uint32_t)rx[1]) << 12U) | (((uint32_t)rx[2]) << 4U) | (rx[3] >> 4U));
    int32_t adc_T =
        (int32_t)((((uint32_t)rx[4]) << 12U) | (((uint32_t)rx[5]) << 4U) | (rx[6] >> 4U));

    if (adc_P == 0x80000 || adc_T == 0x80000 || !adc_P || !adc_T || adc_P == 0xfffff ||
        adc_T == 0xfffff || !s_bmp.T1 || s_bmp.T1 == UINT16_MAX || !s_bmp.P1 ||
        s_bmp.P1 == UINT16_MAX)
        return 0;
    return bmp_calc_q8(adc_T, adc_P, temp_x100);
}

RAM_FUNC void bmp_update(GY91_t *st, uint32_t raw_q8)
{
    if (!st->base_pa_q8)
        st->base_pa_q8 = st->press_pa_q8 = raw_q8;
    /* Carry sub-LSB pressure changes in both directions. */
    int32_t error = (int32_t)raw_q8 - (int32_t)st->press_pa_q8 + st->pressure_remainder;
    int32_t step = error / (1 << BARO_LPF_SHIFT);
    st->pressure_remainder = error % (1 << BARO_LPF_SHIFT);
    st->press_pa_q8 += step;
    st->press_pa = (st->press_pa_q8 + 128U) >> 8U;

    rc_rx_pump();
    /* Local approximation: 8.43 cm/Pa. Differentiate before rounding to cm.
     * At 50 Hz the pressure step maps to -843/2 cm/s per Pa. */
    int32_t dp_q8 = (int32_t)st->base_pa_q8 - (int32_t)st->press_pa_q8;
    st->alt_cm = (dp_q8 * 843LL + (dp_q8 < 0 ? -12800 : 12800)) / 25600;
    int32_t rate = -step * 843 / 2;
    st->vz_q8 += (rate - st->vz_q8) / (1 << BARO_VZ_LPF_SHIFT);
    st->vz_cms = (st->vz_q8 + (st->vz_q8 < 0 ? -128 : 128)) / 256;
}
