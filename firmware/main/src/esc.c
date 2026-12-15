/**
 * @file esc.c
 * @brief Реализация драйвера JHEMCU RuiBet 55A (BLHeli_S 16.7):
 *        DShot300 (SRAM) / PWM 400 Гц + маппинг выходов + DShot реверс (cmd 20/21).
 */
#include "esc.h"
#include "rc.h"

#define DSHOT300_W_T0H      (7U)
#define DSHOT300_W_T1H      (10U)
#define DSHOT300_W_TLOW     (6U)

#define DSHOT_VAL_STOP      (0U)
#define DSHOT_VAL_IDLE      ((uint16_t)(48U + (((uint32_t)(ESC_US_IDLE - 1000U) * 1999UL + 500UL) / 1000UL)))
#define DSHOT_VAL_MAX       (2047U)
#define DSHOT_DIR_REPEATS   (10U)  /* BLHeli_S требует >= 6 повторов с telemetry_bit = 1 */

#define BLHELI_PWM_STOP_US  (1000U)
#define BLHELI_PWM_MIN_US   (1152U)
#define BLHELI_PWM_MAX_US   (1840U)

RAM_FUNC static uint16_t dshot_pack(uint16_t val, bool telem) {
    uint16_t p12 = (uint16_t)(((val & 0x07FFU) << 1U) | (telem ? 1U : 0U));
    uint16_t crc = (p12 ^ (p12 >> 4U) ^ (p12 >> 8U)) & 0x000FU;
    return (uint16_t)((p12 << 4U) | crc);
}

RAM_FUNC static void dshot300_tx_sram(const uint16_t frames[4]) {
    uint32_t zmask[16];
    for (uint32_t i = 0U; i < 16U; i++) {
        uint16_t bit = (uint16_t)(1U << (15U - i));
        uint32_t m = 0U;
        if (!(frames[0] & bit)) m |= 1UL << 0U;
        if (!(frames[1] & bit)) m |= 1UL << 1U;
        if (!(frames[2] & bit)) m |= 1UL << 2U;
        if (!(frames[3] & bit)) m |= 1UL << 3U;
        zmask[i] = m;
    }

    rc_rx_pump();

    uint32_t mstatus;
    __asm__ volatile ("csrrci %0, mstatus, 0x8" : "=r"(mstatus) :: "memory");

    const uint32_t gpio = GPIO0_BASE_ADDR;
    const uint32_t all  = ESC_PINS_MASK;

    for (uint32_t i = 0U; i < 16U; i++) {
        uint32_t zm = zmask[i];
        uint32_t c0 = DSHOT300_W_T0H, c1 = DSHOT300_W_T1H, c2 = DSHOT300_W_TLOW;
        __asm__ volatile (
            "sw   %[all], 0(%[gpio]) \n\t"
            "1: addi %[c0], %[c0], -1 \n\t bnez %[c0], 1b \n\t"
            "sw   %[zm],  4(%[gpio]) \n\t"
            "2: addi %[c1], %[c1], -1 \n\t bnez %[c1], 2b \n\t"
            "sw   %[all], 4(%[gpio]) \n\t"
            "3: addi %[c2], %[c2], -1 \n\t bnez %[c2], 3b \n\t"
            : [c0] "+r"(c0), [c1] "+r"(c1), [c2] "+r"(c2)
            : [gpio] "r"(gpio), [all] "r"(all), [zm] "r"(zm)
            : "memory"
        );
    }

    __asm__ volatile ("csrw mstatus, %0" :: "r"(mstatus) : "memory");
    rc_rx_pump();
}

RAM_FUNC static uint16_t map_dshot(uint16_t us, bool armed) {
    if (!armed || us <= ESC_US_STOP) return DSHOT_VAL_STOP;
    if (us <= ESC_US_IDLE)           return DSHOT_VAL_IDLE;
    if (us >= ESC_US_MAX_LIMIT)      return DSHOT_VAL_MAX;
    return (uint16_t)(DSHOT_VAL_IDLE + (((uint32_t)(us - ESC_US_IDLE) * (uint32_t)(DSHOT_VAL_MAX - DSHOT_VAL_IDLE)) / (uint32_t)(ESC_US_MAX_LIMIT - ESC_US_IDLE)));
}

RAM_FUNC static uint32_t map_pwm_ocr(uint16_t us, bool armed) {
    if (!armed || us <= ESC_US_STOP) return BLHELI_PWM_STOP_US * 32UL;
    if (us >= ESC_US_MAX_LIMIT)      return BLHELI_PWM_MAX_US  * 32UL;
    uint32_t eff = BLHELI_PWM_MIN_US + ((uint32_t)(us - 1000U) * (BLHELI_PWM_MAX_US - BLHELI_PWM_MIN_US)) / 1000UL;
    return eff * 32UL;
}

const char *esc_proto_name(ESC_Proto_t p) {
    return (p == ESC_PROTO_PWM_400) ? "PWM_400Hz" : "DShot300";
}

const char *esc_pin_name(uint8_t phys_idx) {
    static const char *const pins[ESC_MOTORS] = { "D3", "D5", "D6", "D9" };
    return (phys_idx < ESC_MOTORS) ? pins[phys_idx] : "??";
}

const char *esc_motor_name(uint8_t motor_idx) {
    static const char *const names[ESC_MOTORS] = { "M1(RR)", "M2(FR)", "M3(RL)", "M4(FL)" };
    return (motor_idx < ESC_MOTORS) ? names[motor_idx] : "??";
}

void esc_init(ESC_t *drv, ESC_Proto_t proto) {
    PM_CLK_APB_P_SET = PM_CLK_TIM32_1_M | PM_CLK_GPIO0_M | PM_CLK_GPIO1_M;
    PM_TIMER_CFG    &= ~(0x07UL << 3U);

    PAD1_CFG      &= ~(0x03UL << (2U * PIN_SEL_NSS0_D9));
    GPIO1_CLEAR    =  (1UL << PIN_SEL_NSS0_D9);
    GPIO1_DIR_OUT  =  (1UL << PIN_SEL_NSS0_D9);

    PAD0_PUPD = (PAD0_PUPD & ~0xFFUL) | 0xAAUL;
    PAD0_DS   = (PAD0_DS   & ~0xFFUL) | 0xAAUL;

    drv->ch_map[0]    = ESC_CH_IDX_RR;
    drv->ch_map[1]    = ESC_CH_IDX_FR;
    drv->ch_map[2]    = ESC_CH_IDX_RL;
    drv->ch_map[3]    = ESC_CH_IDX_FL;
    drv->motor_rev[0] = ESC_REV_RR;
    drv->motor_rev[1] = ESC_REV_FR;
    drv->motor_rev[2] = ESC_REV_RL;
    drv->motor_rev[3] = ESC_REV_FL;
    drv->dir_cmd_rem  = 0U;

    drv->armed   = false;
    drv->slew_en = ESC_SLEW_ENABLE_DEFAULT;
    esc_select_proto(drv, proto);
}

void esc_select_proto(ESC_t *drv, ESC_Proto_t proto) {
    static const uint16_t stop[ESC_MOTORS] = { ESC_US_STOP, ESC_US_STOP, ESC_US_STOP, ESC_US_STOP };
    drv->armed       = false;
    drv->protocol    = proto;
    drv->dir_cmd_rem = 0U;

    TIM32_1->ENABLE = 0UL;
    GPIO0_CLEAR     = ESC_PINS_MASK;
    GPIO0_DIR_OUT   = ESC_PINS_MASK;
    PAD0_CFG       &= ~0xFFUL;
    delay_us(1500000UL);

    for (uint32_t ch = 0U; ch < ESC_MOTORS; ch++) {
        drv->target_us[ch]   = ESC_US_STOP;
        drv->current_us[ch]  = ESC_US_STOP;
        drv->dshot_val[ch]   = 0U;
        drv->dshot_frame[ch] = 0U;
        drv->pwm_ocr[ch]     = 0U;
    }

    if (proto == ESC_PROTO_PWM_400) {
        TIM32_1->PRESCALE  = 0UL;
        TIM32_1->TOP       = 79999UL;
        TIM32_1->CONTROL   = 0UL;
        TIM32_1->INT_MASK  = 0UL;
        TIM32_1->INT_CLEAR = 0xFFUL;
        uint32_t stop_ocr  = BLHELI_PWM_STOP_US * 32UL;
        for (uint32_t ch = 0U; ch < ESC_MOTORS; ch++) {
            drv->pwm_ocr[ch]      = stop_ocr;
            TIM32_1->CH[ch].OCR   = stop_ocr;
            TIM32_1->CH[ch].CNTRL = (1UL << 7U) | (0x03UL << 5U);
        }
        PAD0_CFG        = (PAD0_CFG & ~0xFFUL) | 0xAAUL;
        TIM32_1->ENABLE = 0x02UL;
        TIM32_1->ENABLE = 0x01UL;
    }

    /* 2.0 с чистых нулей для армирования BLHeli_S 16.7 */
    uint32_t t = SCR1_MTIME;
    for (uint32_t i = 0U; i < 1000U; i++) {
        while ((int32_t)(SCR1_MTIME - t) < 0) {}
        t += LOOP_PERIOD_US;
        esc_write_500hz(drv, stop);
    }

    /* Применяем заданные в user_config.h направления вращения (cmd 20/21) */
    if (proto == ESC_PROTO_DSHOT300) {
        drv->dir_cmd_rem = DSHOT_DIR_REPEATS;
        for (uint32_t i = 0U; i < (DSHOT_DIR_REPEATS + 25U); i++) {
            while ((int32_t)(SCR1_MTIME - t) < 0) {}
            t += LOOP_PERIOD_US;
            esc_write_500hz(drv, stop);
        }
    }
}

RAM_FUNC void esc_set_armed(ESC_t *drv, bool arm) {
    static const uint16_t stop[ESC_MOTORS] = { ESC_US_STOP, ESC_US_STOP, ESC_US_STOP, ESC_US_STOP };
    if (drv->armed == arm) return;
    drv->armed       = arm;
    drv->dir_cmd_rem = 0U;
    for (uint32_t m = 0U; m < ESC_MOTORS; m++) {
        drv->target_us[m]  = arm ? ESC_US_IDLE : ESC_US_STOP;
        drv->current_us[m] = arm ? ESC_US_IDLE : ESC_US_STOP;
    }
    if (!arm) esc_write_500hz(drv, stop);
}

RAM_FUNC void esc_apply_dir_async(ESC_t *drv) {
    if (!drv->armed && (drv->protocol == ESC_PROTO_DSHOT300)) {
        drv->dir_cmd_rem = DSHOT_DIR_REPEATS;
    }
}

void esc_toggle_dir(ESC_t *drv, uint8_t motor_idx) {
    if (drv->armed || motor_idx >= ESC_MOTORS) return;
    drv->motor_rev[motor_idx] = !drv->motor_rev[motor_idx];
    esc_apply_dir_async(drv);
}

void esc_beep(ESC_t *drv, uint16_t cmd) {
    if (drv->armed || drv->protocol != ESC_PROTO_DSHOT300) return;
    uint16_t pkt = dshot_pack(cmd, true);
    uint16_t f[4] = { pkt, pkt, pkt, pkt };
    uint32_t t = SCR1_MTIME;
    for (uint32_t r = 0U; r < 15U; r++) {
        while ((int32_t)(SCR1_MTIME - t) < 0) {}
        t += LOOP_PERIOD_US;
        dshot300_tx_sram(f);
    }
}

RAM_FUNC void esc_write_500hz(ESC_t *drv, const uint16_t m_us[ESC_MOTORS]) {
    for (uint32_t m = 0U; m < ESC_MOTORS; m++) {
        if (!drv->armed) {
            drv->target_us[m] = drv->current_us[m] = ESC_US_STOP;
            continue;
        }
        uint16_t tgt = m_us[m];
        if (tgt <= ESC_US_STOP) {
            drv->target_us[m] = drv->current_us[m] = ESC_US_STOP;
            continue;
        }
        if (tgt < ESC_US_IDLE)      tgt = ESC_US_IDLE;
        if (tgt > ESC_US_MAX_LIMIT) tgt = ESC_US_MAX_LIMIT;
        drv->target_us[m] = tgt;

        if (drv->slew_en) {
            uint16_t cur = drv->current_us[m];
            if      (tgt > cur + ESC_SLEW_US_PER_TICK)        drv->current_us[m] = (uint16_t)(cur + ESC_SLEW_US_PER_TICK);
            else if (cur > tgt + (ESC_SLEW_US_PER_TICK * 2U)) drv->current_us[m] = (uint16_t)(cur - (ESC_SLEW_US_PER_TICK * 2U));
            else                                              drv->current_us[m] = tgt;
        } else {
            drv->current_us[m] = tgt;
        }
    }

    if (drv->protocol == ESC_PROTO_PWM_400) {
        for (uint32_t m = 0U; m < ESC_MOTORS; m++) {
            uint8_t  phys = drv->ch_map[m];
            uint32_t ocr  = map_pwm_ocr(drv->current_us[m], drv->armed);
            if (drv->pwm_ocr[phys] != ocr) {
                drv->pwm_ocr[phys]    = ocr;
                TIM32_1->CH[phys].OCR = ocr;
            }
        }
    } else {
        if (!drv->armed && (drv->dir_cmd_rem > 0U)) {
            drv->dir_cmd_rem--;
            for (uint32_t m = 0U; m < ESC_MOTORS; m++) {
                uint8_t  phys = drv->ch_map[m];
                uint16_t cmd  = drv->motor_rev[m] ? DSHOT_CMD_SPIN_REV : DSHOT_CMD_SPIN_NORM;
                drv->dshot_val[m]      = cmd;
                drv->dshot_frame[phys] = dshot_pack(cmd, true);
            }
        } else {
            drv->dir_cmd_rem = 0U;
            for (uint32_t m = 0U; m < ESC_MOTORS; m++) {
                uint8_t  phys = drv->ch_map[m];
                uint16_t dval = map_dshot(drv->current_us[m], drv->armed);
                drv->dshot_val[m]      = dval;
                drv->dshot_frame[phys] = dshot_pack(dval, false);
            }
        }
        dshot300_tx_sram(drv->dshot_frame);
    }
}
