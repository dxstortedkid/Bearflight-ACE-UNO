/* SPDX-License-Identifier: GPL-3.0-only */
#include "sensors.h"
#include "rc.h"

static struct
{
    uint16_t T1, P1;
    int16_t T2, T3, P2, P3, P4, P5, P6, P7, P8, P9;
    int32_t t_fine;
} s_bmp;

void bmp_load_coefficients(const uint8_t c[24])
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
}

/* Preserve the v4.6 Q24.8 pressure calculation and 32-bit division. */
RAM_FUNC static uint32_t bmp_calc_q8(int32_t adc_T, int32_t adc_P, int32_t *temp_x100)
{
    int32_t v1 = ((((adc_T >> 3) - ((int32_t)s_bmp.T1 << 1))) * (int32_t)s_bmp.T2) >> 11;
    int32_t dT = (adc_T >> 4) - (int32_t)s_bmp.T1;
    s_bmp.t_fine = v1 + ((((dT * dT) >> 12) * (int32_t)s_bmp.T3) >> 14);
    *temp_x100 = (s_bmp.t_fine * 5 + 128) >> 8;

    int32_t var1 = (s_bmp.t_fine >> 1) - 64000L;
    int32_t var2 = (((var1 >> 2) * (var1 >> 2)) >> 11) * (int32_t)s_bmp.P6;
    var2 = var2 + ((var1 * (int32_t)s_bmp.P5) * 2L);
    var2 = (var2 >> 2) + ((int32_t)s_bmp.P4 * 65536L);
    var1 = ((((int32_t)s_bmp.P3 * (((var1 >> 2) * (var1 >> 2)) >> 13)) >> 3) +
            (((int32_t)s_bmp.P2 * var1) >> 1)) >>
           18;
    var1 = ((32768L + var1) * (int32_t)s_bmp.P1) >> 15;
    if (var1 <= 0L)
        return 0U;

    int32_t raw_diff = (1048576L - adc_P) - (var2 >> 12);
    if (raw_diff <= 0L)
        return 0U;

    uint32_t num = (uint32_t)raw_diff * 3125UL;
    uint32_t uvar = (uint32_t)var1;
    uint32_t q = num / uvar;
    uint32_t r = num - (q * uvar);
    uint32_t p_q8 = (q << 9U) + ((r << 9U) / uvar);

    int32_t p_pa = (int32_t)(p_q8 >> 8U);
    int32_t c1 = ((int32_t)s_bmp.P9 * (((p_pa >> 3) * (p_pa >> 3)) >> 13)) >> 12;
    int32_t c2 = ((p_pa >> 2) * (int32_t)s_bmp.P8) >> 13;
    int32_t res = (int32_t)p_q8 + ((c1 + c2 + (int32_t)s_bmp.P7) * 16L);
    return (res > 0) ? (uint32_t)res : 0U;
}

RAM_FUNC uint32_t bmp_decode(const uint8_t rx[7], int32_t *temp_x100)
{
    int32_t adc_P =
        (int32_t)((((uint32_t)rx[1]) << 12U) | (((uint32_t)rx[2]) << 4U) | (rx[3] >> 4U));
    int32_t adc_T =
        (int32_t)((((uint32_t)rx[4]) << 12U) | (((uint32_t)rx[5]) << 4U) | (rx[6] >> 4U));

    if (adc_P < 300000L || adc_T < 300000L)
        return 0;
    return bmp_calc_q8(adc_T, adc_P, temp_x100);
}

RAM_FUNC void bmp_update(GY91_t *st, uint32_t raw_q8)
{
    st->press_pa_q8 = (uint32_t)((int32_t)st->press_pa_q8 +
                                 (((int32_t)raw_q8 - (int32_t)st->press_pa_q8) >> BARO_LPF_SHIFT));
    st->press_pa = (st->press_pa_q8 + 128U) >> 8U;

    rc_rx_pump();
    int32_t dp_q8 = (int32_t)st->base_pa_q8 - (int32_t)st->press_pa_q8;
    int32_t alt = ((dp_q8 >> 4) * 843L) / 1600L;
    st->vz_cms += ((alt - st->alt_cm) * 50 - st->vz_cms) >> BARO_VZ_LPF_SHIFT;
    st->alt_cm = alt;
}
