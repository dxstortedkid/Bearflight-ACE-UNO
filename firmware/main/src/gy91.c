/**
 * @file gy91.c
 * @brief Реализация драйвера GY-91 (MPU-6500/9250 + BMP280) по SPI_1 для К1948ВК018.
 */
#include "gy91.h"
#include "hal/board_pins.h"
#include "hal/timebase.h"
#include "tune_cfg.h"
#include "rc.h"

#define SPI_EN_M          (1UL << 0)
#define SPI_CLR_TX_M      (1UL << 2)
#define SPI_CLR_RX_M      (1UL << 3)
#define SPI_CFG_BASE      ((1UL << 14) | (0x0EUL << 10) | (1UL << 2) | (1UL << 1) | (1UL << 0))
#define SPI_DIV_1MHZ      (0x04UL)
#define SPI_DIV_8MHZ      (0x01UL)
#define SPI_ST_ERR_M      ((1UL << 0) | (1UL << 1))
#define SPI_ST_TX_FULL_M  (1UL << 3)
#define SPI_ST_RX_NE_M    (1UL << 4)
#define SPI_ST_ACTIVE_M   (1UL << 15)
#define SPI_FIFO_DEPTH    (8U)

#define DEV_MPU           (0U)
#define DEV_BMP           (1U)

#define SPI_READ          (0x80U)
#define MPU_SMPLRT_DIV    (0x19U)
#define MPU_CONFIG        (0x1AU)
#define MPU_GYRO_CFG      (0x1BU)
#define MPU_ACCEL_CFG     (0x1CU)
#define MPU_ACCEL_CFG2    (0x1DU)
#define MPU_ACCEL_XOUT_H  (0x3BU)
#define MPU_USER_CTRL     (0x6AU)
#define MPU_PWR_MGMT_1    (0x6BU)
#define MPU_PWR_MGMT_2    (0x6CU)
#define MPU_WHO_AM_I      (0x75U)

#define BMP_CALIB_00      (0x88U)
#define BMP_ID            (0xD0U)
#define BMP_CTRL_MEAS     (0xF4U)
#define BMP_CONFIG        (0xF5U)
#define BMP_PRESS_MSB     (0xF7U)

#define GYRO_LSB_Q16      (3996L)
#define ACCEL_Q16_MULT    (16L)

static struct {
    uint16_t T1, P1;
    int16_t  T2, T3, P2, P3, P4, P5, P6, P7, P8, P9;
    int32_t  t_fine, prev_alt_cm;
} s_bmp;

static struct {
    uint16_t sample;
    uint8_t  bus_fail_cnt;
    int32_t  sa[3];
    int32_t  sg[3];
    int16_t  gmin[3];
    int16_t  gmax[3];
    int16_t  last_g[3];
    uint32_t sum_p; /* <= 64 * 120000 * 256 = 1.97e9 < 2^32 (без __udivdi3) */
    uint32_t cnt_p;
} s_cal;

FORCE_INLINE void cs_select(uint32_t dev) {
    if (dev == DEV_MPU) MPU_CS_GPIO_CLR = (1UL << MPU_CS_PIN);
    else                GPIO1_CLEAR     = (1UL << PIN_BMP_CSB);
}

FORCE_INLINE void cs_release(uint32_t dev) {
    if (dev == DEV_MPU) MPU_CS_GPIO_SET = (1UL << MPU_CS_PIN);
    else                GPIO1_SET_STATE = (1UL << PIN_BMP_CSB);
}

FORCE_INLINE q16_t wrap_deg_180(q16_t deg) {
    while (deg >  Q16_FROM_INT(180))  deg -= Q16_FROM_INT(360);
    while (deg <= Q16_FROM_INT(-180)) deg += Q16_FROM_INT(360);
    return deg;
}

static void spi1_set_div(uint32_t div) {
    SPI1->ENABLE = 0UL;
    SPI1->ENABLE = SPI_CLR_RX_M | SPI_CLR_TX_M;
    SPI1->TX_THR = 1UL;
    SPI1->DELAY  = 0UL;
    SPI1->CONFIG = SPI_CFG_BASE | ((div & 0x07UL) << 3U);
    SPI1->ENABLE = SPI_EN_M;
}

RAM_FUNC static bool spi1_burst(uint32_t dev, const uint8_t *tx, uint8_t *rx, uint32_t len) {
    if (SPI1->STATUS & SPI_ST_ERR_M) {
        SPI1->ENABLE = 0UL;
        SPI1->ENABLE = SPI_CLR_RX_M | SPI_CLR_TX_M;
        SPI1->ENABLE = SPI_EN_M;
    }

    cs_select(dev);

    uint32_t tx_i = 0U, rx_i = 0U;
    uint32_t guard = len * 256U;
    while ((rx_i < len) && (--guard > 0U)) {
        uint32_t st = SPI1->STATUS;
        if ((tx_i < len) && ((tx_i - rx_i) < SPI_FIFO_DEPTH) && !(st & SPI_ST_TX_FULL_M)) {
            SPI1->TXDATA = tx ? tx[tx_i] : 0x00U;
            tx_i++;
        }
        if (st & SPI_ST_RX_NE_M) {
            uint8_t b = (uint8_t)SPI1->RXDATA;
            if (rx) rx[rx_i] = b;
            rx_i++;
        }
    }

    guard = 128U;
    while ((SPI1->STATUS & SPI_ST_ACTIVE_M) && (--guard > 0U)) {}
    cs_release(dev);

    return (rx_i == len);
}

static void reg_write(uint32_t dev, uint8_t reg, uint8_t val) {
    uint8_t tx[2] = { (uint8_t)(reg & 0x7FU), val };
    spi1_burst(dev, tx, 0, 2U);
}

static uint8_t reg_read(uint32_t dev, uint8_t reg) {
    uint8_t tx[2] = { (uint8_t)(reg | SPI_READ), 0x00U };
    uint8_t rx[2] = { 0U, 0U };
    spi1_burst(dev, tx, rx, 2U);
    return rx[1];
}

RAM_FUNC static q16_t fast_atan2_deg_q16(q16_t y, q16_t x) {
    if (x == 0 && y == 0) return 0;
    uint32_t ay = (uint32_t)((y < 0) ? -y : y);
    uint32_t ax = (uint32_t)((x < 0) ? -x : x);
    while ((ay | ax) > 0x7FFFUL) { ay >>= 1U; ax >>= 1U; }

    q16_t r, angle;
    if (ax >= ay) {
        r = (q16_t)((ay << 16U) / ax);
        angle = q16_mul(Q16_FROM_INT(45), r) + q16_mul(Q16_FROM_FLOAT(15.6), q16_mul(r, Q16_ONE - r));
    } else {
        r = (q16_t)((ax << 16U) / ay);
        angle = Q16_FROM_INT(90) - (q16_mul(Q16_FROM_INT(45), r) + q16_mul(Q16_FROM_FLOAT(15.6), q16_mul(r, Q16_ONE - r)));
    }
    if (x < 0) angle = Q16_FROM_INT(180) - angle;
    return (y < 0) ? -angle : angle;
}

RAM_FUNC static q16_t fast_hypot_q16(q16_t a, q16_t b) {
    int32_t  a8 = a >> 8, b8 = b >> 8;
    uint32_t sum = (uint32_t)(a8 * a8 + b8 * b8);
    uint32_t res = 0U, bit = 1UL << 30U;
    while (bit > sum) bit >>= 2U;
    while (bit != 0U) {
        if (sum >= res + bit) { sum -= res + bit; res = (res >> 1U) + bit; }
        else                  { res >>= 1U; }
        bit >>= 2U;
    }
    return (q16_t)(res << 8U);
}

/* Быстрая 32-битная компенсация BMP280 в Q24.8 (SRAM, аппаратный divu ~4 мкс вместо ~135 мкс __divdi3) */
RAM_FUNC static uint32_t bmp_calc_q8(int32_t adc_T, int32_t adc_P, int32_t *temp_x100) {
    int32_t v1 = ((((adc_T >> 3) - ((int32_t)s_bmp.T1 << 1))) * (int32_t)s_bmp.T2) >> 11;
    int32_t dT = (adc_T >> 4) - (int32_t)s_bmp.T1;
    s_bmp.t_fine = v1 + ((((dT * dT) >> 12) * (int32_t)s_bmp.T3) >> 14);
    *temp_x100 = (s_bmp.t_fine * 5 + 128) >> 8;

    int32_t var1 = (s_bmp.t_fine >> 1) - 64000L;
    int32_t var2 = (((var1 >> 2) * (var1 >> 2)) >> 11) * (int32_t)s_bmp.P6;
    var2 = var2 + ((var1 * (int32_t)s_bmp.P5) * 2L);
    var2 = (var2 >> 2) + ((int32_t)s_bmp.P4 * 65536L);
    var1 = ((((int32_t)s_bmp.P3 * (((var1 >> 2) * (var1 >> 2)) >> 13)) >> 3) + (((int32_t)s_bmp.P2 * var1) >> 1)) >> 18;
    var1 = ((32768L + var1) * (int32_t)s_bmp.P1) >> 15;
    if (var1 <= 0L) return 0U;

    int32_t raw_diff = (1048576L - adc_P) - (var2 >> 12);
    if (raw_diff <= 0L) return 0U;

    uint32_t num  = (uint32_t)raw_diff * 3125UL;
    uint32_t uvar = (uint32_t)var1;
    uint32_t q    = num / uvar;
    uint32_t r    = num - (q * uvar);
    uint32_t p_q8 = (q << 9U) + ((r << 9U) / uvar);

    int32_t p_pa = (int32_t)(p_q8 >> 8U);
    int32_t c1   = ((int32_t)s_bmp.P9 * (((p_pa >> 3) * (p_pa >> 3)) >> 13)) >> 12;
    int32_t c2   = ((p_pa >> 2) * (int32_t)s_bmp.P8) >> 13;
    int32_t res  = (int32_t)p_q8 + ((c1 + c2 + (int32_t)s_bmp.P7) * 16L);
    return (res > 0) ? (uint32_t)res : 0U;
}

RAM_FUNC static void apply_board_rot(int16_t v[3]) {
    int16_t x = v[0], y = v[1], z = v[2];
#if CFG_IMU_FLIP_180
    y = (int16_t)(-y);
    z = (int16_t)(-z);
#endif
#if CFG_IMU_YAW_ROT_DEG == 90
    v[0] = (int16_t)(-y); v[1] = x; v[2] = z;
#elif CFG_IMU_YAW_ROT_DEG == 180
    v[0] = (int16_t)(-x); v[1] = (int16_t)(-y); v[2] = z;
#elif CFG_IMU_YAW_ROT_DEG == 270
    v[0] = y; v[1] = (int16_t)(-x); v[2] = z;
#else
    v[0] = x; v[1] = y; v[2] = z;
#endif
}

RAM_FUNC static bool imu_frame_is_bus_dead(const int16_t a[3], const int16_t g[3]) {
    bool all_zero = (a[0] == 0  && a[1] == 0  && a[2] == 0  && g[0] == 0  && g[1] == 0  && g[2] == 0);
    bool all_ff   = (a[0] == -1 && a[1] == -1 && a[2] == -1 && g[0] == -1 && g[1] == -1 && g[2] == -1);
    return (all_zero || all_ff);
}

RAM_FUNC static void cal_reset_window(void) {
    s_cal.sample = 0U;
    s_cal.sum_p  = 0U;
    s_cal.cnt_p  = 0U;
    for (int k = 0; k < 3; k++) {
        s_cal.sa[k]   = 0;
        s_cal.sg[k]   = 0;
        s_cal.gmin[k] = 32767;
        s_cal.gmax[k] = -32768;
    }
}

bool gy91_init(GY91_t *st) {
    uint8_t *z = (uint8_t *)st;
    for (uint32_t i = 0U; i < sizeof(*st); i++) z[i] = 0U;

    PM_CLK_APB_P_SET = PM_CLK_SPI1_M | PM_CLK_GPIO1_M | MPU_CS_CLK_M;

    PAD1_CFG  = (PAD1_CFG  & ~0xFFUL) | 0x55UL;
    uint32_t p1_pupd_m = (0x03UL << 0U) | (0x03UL << 6U);
    PAD1_PUPD = (PAD1_PUPD & ~p1_pupd_m) | ((0x01UL << 0U) | (0x01UL << 6U));
    uint32_t p1_ds_m   = (0x03UL << 2U) | (0x03UL << 4U);
    PAD1_DS   = (PAD1_DS   & ~p1_ds_m)   | ((0x02UL << 2U) | (0x02UL << 4U));

    uint32_t mpu_sh = 2U * MPU_CS_PIN;
    MPU_CS_PAD_CFG  &= ~(0x03UL << mpu_sh);
    MPU_CS_PAD_PUPD  = (MPU_CS_PAD_PUPD & ~(0x03UL << mpu_sh)) | (0x01UL << mpu_sh);
    MPU_CS_PAD_DS    = (MPU_CS_PAD_DS   & ~(0x03UL << mpu_sh)) | (0x02UL << mpu_sh);
    MPU_CS_GPIO_SET  = (1UL << MPU_CS_PIN);
    MPU_CS_GPIO_OUT  = (1UL << MPU_CS_PIN);

#if BARO_ENABLED
    uint32_t bmp_sh = 2U * PIN_BMP_CSB;
    PAD1_CFG  &= ~(0x03UL << bmp_sh);
    PAD1_PUPD  = (PAD1_PUPD & ~(0x03UL << bmp_sh)) | (0x01UL << bmp_sh);
    PAD1_DS    = (PAD1_DS   & ~(0x03UL << bmp_sh)) | (0x02UL << bmp_sh);
    GPIO1_SET_STATE = (1UL << PIN_BMP_CSB);
    GPIO1_DIR_OUT   = (1UL << PIN_BMP_CSB);
#endif

    spi1_set_div(SPI_DIV_1MHZ);
    delay_us(10000U);

    reg_write(DEV_MPU, MPU_PWR_MGMT_1, 0x80U);
    delay_us(50000U);
    reg_write(DEV_MPU, MPU_PWR_MGMT_1, 0x01U);
    reg_write(DEV_MPU, MPU_USER_CTRL,  0x10U);
    reg_write(DEV_MPU, MPU_PWR_MGMT_2, 0x00U);
    delay_us(10000U);

    st->mpu_who_am_i = reg_read(DEV_MPU, MPU_WHO_AM_I);
    reg_write(DEV_MPU, MPU_CONFIG,     0x03U);
    reg_write(DEV_MPU, MPU_GYRO_CFG,   0x18U);
    reg_write(DEV_MPU, MPU_ACCEL_CFG,  0x10U);
    reg_write(DEV_MPU, MPU_ACCEL_CFG2, 0x03U);
    reg_write(DEV_MPU, MPU_SMPLRT_DIV, 0x01U);

#if BARO_ENABLED
    (void)reg_read(DEV_BMP, BMP_ID);
    st->bmp_chip_id = reg_read(DEV_BMP, BMP_ID);
    st->bmp_ok = (st->bmp_chip_id == 0x58U || st->bmp_chip_id == 0x60U);
    if (st->bmp_ok) {
        uint8_t tx[25] = { (uint8_t)(BMP_CALIB_00 | SPI_READ) }, rx[25] = { 0 };
        spi1_burst(DEV_BMP, tx, rx, 25U);
        const uint8_t *c = &rx[1];
        s_bmp.T1 = (uint16_t)(((uint16_t)c[1]  << 8U) | c[0]);
        s_bmp.T2 = (int16_t) (((uint16_t)c[3]  << 8U) | c[2]);
        s_bmp.T3 = (int16_t) (((uint16_t)c[5]  << 8U) | c[4]);
        s_bmp.P1 = (uint16_t)(((uint16_t)c[7]  << 8U) | c[6]);
        s_bmp.P2 = (int16_t) (((uint16_t)c[9]  << 8U) | c[8]);
        s_bmp.P3 = (int16_t) (((uint16_t)c[11] << 8U) | c[10]);
        s_bmp.P4 = (int16_t) (((uint16_t)c[13] << 8U) | c[12]);
        s_bmp.P5 = (int16_t) (((uint16_t)c[15] << 8U) | c[14]);
        s_bmp.P6 = (int16_t) (((uint16_t)c[17] << 8U) | c[16]);
        s_bmp.P7 = (int16_t) (((uint16_t)c[19] << 8U) | c[18]);
        s_bmp.P8 = (int16_t) (((uint16_t)c[21] << 8U) | c[20]);
        s_bmp.P9 = (int16_t) (((uint16_t)c[23] << 8U) | c[22]);

        reg_write(DEV_BMP, BMP_CONFIG,    0x10U);
        reg_write(DEV_BMP, BMP_CTRL_MEAS, 0x57U);
        delay_us(40000U);
    }
#else
    st->bmp_chip_id = 0x00U;
    st->bmp_ok      = false;
#endif

    spi1_set_div(SPI_DIV_8MHZ);
    bool ok = (st->mpu_who_am_i == 0x70U || st->mpu_who_am_i == 0x71U || st->mpu_who_am_i == 0x73U);
    gy91_cal_start(st);
    return ok;
}

void gy91_cal_start(GY91_t *st) {
    st->cal_ok         = false;
    st->cal_done       = false;
    s_cal.bus_fail_cnt = 0U;
    cal_reset_window();
}

RAM_FUNC bool gy91_cal_step_500hz(GY91_t *st) {
    if (st->cal_done) return true;

    uint8_t imu_tx[15] = { (uint8_t)(MPU_ACCEL_XOUT_H | SPI_READ) }, imu_rx[15] = { 0 };
    bool bus_ok = spi1_burst(DEV_MPU, imu_tx, imu_rx, 15U);
    rc_rx_pump();
    int16_t a[3] = {
        (int16_t)(((uint16_t)imu_rx[1]  << 8U) | imu_rx[2]),
        (int16_t)(((uint16_t)imu_rx[3]  << 8U) | imu_rx[4]),
        (int16_t)(((uint16_t)imu_rx[5]  << 8U) | imu_rx[6])
    };
    int16_t g[3] = {
        (int16_t)(((uint16_t)imu_rx[9]  << 8U) | imu_rx[10]),
        (int16_t)(((uint16_t)imu_rx[11] << 8U) | imu_rx[12]),
        (int16_t)(((uint16_t)imu_rx[13] << 8U) | imu_rx[14])
    };

    /* Аппаратный сбой шины SPI -> авария после 3 попыток */
    if (!bus_ok || imu_frame_is_bus_dead(a, g)) {
        st->spi_errors++;
        if (++s_cal.bus_fail_cnt >= 3U) {
            st->cal_ok   = false;
            st->cal_done = true;
            return true;
        }
        cal_reset_window();
        return false;
    }

    s_cal.bus_fail_cnt = 0U;
    s_cal.last_g[0] = g[0]; s_cal.last_g[1] = g[1]; s_cal.last_g[2] = g[2];
    apply_board_rot(a);
    apply_board_rot(g);

    for (int k = 0; k < 3; k++) {
        s_cal.sa[k] += a[k];
        s_cal.sg[k] += g[k];
        if (g[k] < s_cal.gmin[k]) s_cal.gmin[k] = g[k];
        if (g[k] > s_cal.gmax[k]) s_cal.gmax[k] = g[k];
    }

    if (((s_cal.sample & 3U) == 0U) && st->bmp_ok) {
        uint8_t bmp_tx[7] = { (uint8_t)(BMP_PRESS_MSB | SPI_READ) }, bmp_rx[7] = { 0 };
        if (spi1_burst(DEV_BMP, bmp_tx, bmp_rx, 7U)) {
            rc_rx_pump();
            int32_t adc_P = (int32_t)((((uint32_t)bmp_rx[1]) << 12U) | (((uint32_t)bmp_rx[2]) << 4U) | (bmp_rx[3] >> 4U));
            int32_t adc_T = (int32_t)((((uint32_t)bmp_rx[4]) << 12U) | (((uint32_t)bmp_rx[5]) << 4U) | (bmp_rx[6] >> 4U));
            if (adc_P >= 300000L && adc_T >= 300000L) {
                uint32_t p = bmp_calc_q8(adc_T, adc_P, &st->temp_c_x100);
                if (p > 0U) { s_cal.sum_p += p; s_cal.cnt_p++; }
            }
        }
    }

    if (++s_cal.sample < 256U) return false;

    /* Если дрон держали в руках — спокойно перезапускаем окно и ждём покоя 0.5 с */
    for (int k = 0; k < 3; k++) {
        if (((int32_t)s_cal.gmax[k] - (int32_t)s_cal.gmin[k]) > IMU_CAL_MAX_SPREAD) {
            cal_reset_window();
            return false;
        }
    }

    for (int k = 0; k < 3; k++) {
        st->gyro_bias[k]    = s_cal.sg[k] >> 8;
        st->gyr_dps[k]      = 0;
        st->acc_g[k]        = (q16_t)(s_cal.sa[k] >> 8) * ACCEL_Q16_MULT;
        st->prev_raw_gyr[k] = s_cal.last_g[k];
    }
    st->roll_deg  = wrap_deg_180(fast_atan2_deg_q16(st->acc_g[1], st->acc_g[2]) - IMU_TRIM_ROLL_Q16);
    st->pitch_deg = wrap_deg_180(fast_atan2_deg_q16(-st->acc_g[0], fast_hypot_q16(st->acc_g[1], st->acc_g[2])) - IMU_TRIM_PITCH_Q16);
    st->yaw_deg   = 0;

    if (s_cal.cnt_p > 0U) {
        rc_rx_pump();
        st->base_pa_q8  = s_cal.sum_p / s_cal.cnt_p;
        st->press_pa_q8 = st->base_pa_q8;
        st->press_pa    = (st->base_pa_q8 + 128U) >> 8U;
    }
    st->alt_cm         = 0;
    st->vz_cms         = 0;
    st->consec_spi_err = 0U;
    st->frozen_cnt     = 0U;
    s_bmp.prev_alt_cm  = 0;
    st->cal_ok         = true;
    st->cal_done       = true;
    return true;
}

void gy91_reset_zero(GY91_t *st) {
    st->yaw_deg       = 0;
    st->base_pa_q8    = st->press_pa_q8;
    st->alt_cm        = 0;
    st->vz_cms        = 0;
    s_bmp.prev_alt_cm = 0;
}

RAM_FUNC bool gy91_update_imu_500hz(GY91_t *st) {
    uint32_t t0 = time_us();
    uint8_t tx[15] = { (uint8_t)(MPU_ACCEL_XOUT_H | SPI_READ) }, rx[15] = { 0 };

    if (!spi1_burst(DEV_MPU, tx, rx, 15U)) {
        st->spi_errors++;
        if (st->consec_spi_err < 0xFFFFU) st->consec_spi_err++;
        return false;
    }
    st->spi_imu_us = time_us() - t0;
    rc_rx_pump();

    int16_t a[3] = {
        (int16_t)(((uint16_t)rx[1]  << 8U) | rx[2]),
        (int16_t)(((uint16_t)rx[3]  << 8U) | rx[4]),
        (int16_t)(((uint16_t)rx[5]  << 8U) | rx[6])
    };
    int16_t g[3] = {
        (int16_t)(((uint16_t)rx[9]  << 8U) | rx[10]),
        (int16_t)(((uint16_t)rx[11] << 8U) | rx[12]),
        (int16_t)(((uint16_t)rx[13] << 8U) | rx[14])
    };

    if (imu_frame_is_bus_dead(a, g)) {
        st->spi_errors++;
        if (st->consec_spi_err < 0xFFFFU) st->consec_spi_err++;
        return false;
    }
    if (g[0] == st->prev_raw_gyr[0] && g[1] == st->prev_raw_gyr[1] && g[2] == st->prev_raw_gyr[2]) {
        if (st->frozen_cnt < 0xFFFFU) st->frozen_cnt++;
        if (st->frozen_cnt >= 250U) {
            if (st->consec_spi_err < 0xFFFFU) st->consec_spi_err++;
            return false;
        }
    } else {
        st->frozen_cnt      = 0U;
        st->prev_raw_gyr[0] = g[0];
        st->prev_raw_gyr[1] = g[1];
        st->prev_raw_gyr[2] = g[2];
    }

    st->consec_spi_err = 0U;
    apply_board_rot(a);
    apply_board_rot(g);

    for (int i = 0; i < 3; i++) {
        st->raw_acc[i] = a[i];
        st->raw_gyr[i] = g[i];
        q16_t gi = (q16_t)(g[i] - st->gyro_bias[i]) * GYRO_LSB_Q16;
        q16_t ai = ((q16_t)a[i]) * ACCEL_Q16_MULT;
        st->gyr_dps[i] += q16_mul(IMU_LPF_ALPHA_Q16, gi - st->gyr_dps[i]);
        st->acc_g[i]   += q16_mul(IMU_LPF_ALPHA_Q16, ai - st->acc_g[i]);
    }

    st->roll_deg  = wrap_deg_180(st->roll_deg  + q16_mul(st->gyr_dps[0], LOOP_DT_Q16));
    st->pitch_deg = wrap_deg_180(st->pitch_deg + q16_mul(st->gyr_dps[1], LOOP_DT_Q16));
    st->yaw_deg   = wrap_deg_180(st->yaw_deg   + q16_mul(st->gyr_dps[2], LOOP_DT_Q16));

    rc_rx_pump();
    q16_t yz = fast_hypot_q16(st->acc_g[1], st->acc_g[2]);
    q16_t acc_pitch = fast_atan2_deg_q16(-st->acc_g[0], yz) - IMU_TRIM_PITCH_Q16;
    st->pitch_deg = wrap_deg_180(st->pitch_deg + q16_mul(COMP_GAMMA_Q16, wrap_deg_180(acc_pitch - st->pitch_deg)));
    rc_rx_pump();
    if (yz > GIMBAL_YZ_MIN_Q16) {
        q16_t acc_roll = fast_atan2_deg_q16(st->acc_g[1], st->acc_g[2]) - IMU_TRIM_ROLL_Q16;
        st->roll_deg = wrap_deg_180(st->roll_deg + q16_mul(COMP_GAMMA_Q16, wrap_deg_180(acc_roll - st->roll_deg)));
    }

    st->imu_step_us = time_us() - t0;
    return true;
}

RAM_FUNC bool gy91_update_baro_50hz(GY91_t *st) {
    if (!st->bmp_ok) return false;

    uint8_t tx[7] = { (uint8_t)(BMP_PRESS_MSB | SPI_READ) }, rx[7] = { 0 };
    if (!spi1_burst(DEV_BMP, tx, rx, 7U)) {
        st->spi_errors++;
        return false;
    }
    rc_rx_pump();

    int32_t adc_P = (int32_t)((((uint32_t)rx[1]) << 12U) | (((uint32_t)rx[2]) << 4U) | (rx[3] >> 4U));
    int32_t adc_T = (int32_t)((((uint32_t)rx[4]) << 12U) | (((uint32_t)rx[5]) << 4U) | (rx[6] >> 4U));
    if (adc_P < 300000L || adc_T < 300000L) return false;

    uint32_t raw_q8 = bmp_calc_q8(adc_T, adc_P, &st->temp_c_x100);
    if (raw_q8 == 0U) return false;

    st->press_pa_q8 = (uint32_t)((int32_t)st->press_pa_q8 + (((int32_t)raw_q8 - (int32_t)st->press_pa_q8) >> BARO_LPF_SHIFT));
    st->press_pa    = (st->press_pa_q8 + 128U) >> 8U;

    rc_rx_pump();
    int32_t dp_q8   = (int32_t)st->base_pa_q8 - (int32_t)st->press_pa_q8;
    int32_t alt     = ((dp_q8 >> 4) * 843L) / 1600L;
    st->vz_cms     += ((alt - s_bmp.prev_alt_cm) * 50 - st->vz_cms) >> BARO_VZ_LPF_SHIFT;
    st->alt_cm      = alt;
    s_bmp.prev_alt_cm = alt;
    return true;
}
