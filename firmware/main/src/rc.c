/**
 * @file rc.c
 * @brief Реализация протокола FlySky i-BUS (32 байта, 115200 8N1) на USART_1 в SRAM.
 */
#include "rc.h"
#include "hal/board_pins.h"
#include "hal/timebase.h"

#define IBUS_LEN        (32U)
#define IBUS_HDR0       (0x20U)
#define IBUS_HDR1       (0x40U)

#define USART_FLG_ERR_M (0x0FUL)       /* PE | FE | NF | ORE */
#define USART_FLG_RXNE  (1UL << 5U)
#define USART_FLG_REACK (1UL << 22U)

/* Внутренний кольцевой буфер приёма в SRAM (64 байта = 2 полных кадра i-BUS) */
#define RC_RING_SZ      (64U)
#define RC_RING_MASK    (RC_RING_SZ - 1U)

static uint8_t  s_ring_b[RC_RING_SZ];
static uint32_t s_ring_t[RC_RING_SZ];
static uint32_t s_ring_head = 0U;
static uint32_t s_ring_tail = 0U;
static uint32_t s_ring_err  = 0U;
static bool     s_rc_ready  = false;

RAM_FUNC static q16_t stick_norm_q16(uint16_t us, int32_t deadband) {
    int32_t d = (int32_t)us - 1500;
    if      (d >  deadband) d -= deadband;
    else if (d < -deadband) d += deadband;
    else                    return 0;

    int32_t span = 500 - deadband;
    if (d >  span) d =  span;
    if (d < -span) d = -span;
    return (q16_t)((d * 65536L) / span);
}

bool rc_enabled(void) {
    return true;
}

void rc_init(RC_t *rc, uint32_t baud_div) {
    uint8_t *z = (uint8_t *)rc;
    for (uint32_t i = 0U; i < sizeof(*rc); i++) z[i] = 0U;

    for (uint32_t i = 0U; i < RC_CHANNELS; i++) rc->ch[i] = 1500U;
    rc->ch[RC_CH_THR]  = ESC_US_STOP;
    rc->ch[RC_CH_ARM]  = 1000U;
    rc->ch[RC_CH_MODE] = 1000U;
    rc->thr_us         = ESC_US_STOP;

    s_ring_head = s_ring_tail = s_ring_err = 0U;

    PM_CLK_APB_P_SET = PM_CLK_USART1_M | PM_CLK_GPIO1_M;

    uint32_t shift = 2U * PIN_IBUS_RX;
    PAD1_CFG  = (PAD1_CFG  & ~(0x03UL << shift)) | (0x01UL << shift);
    PAD1_PUPD = (PAD1_PUPD & ~(0x03UL << shift)) | (0x01UL << shift);

    USART1_CTRL1   = 0UL;
    USART1_DIVIDER = baud_div;
    USART1_FLAGS   = USART_FLG_ERR_M;
    USART1_CTRL1   = (1UL << 2U) | (1UL << 0U); /* RE | UE (только приём) */
    while ((USART1_FLAGS & USART_FLG_REACK) == 0UL) {}
    s_rc_ready = true;
}

void rc_flush_rx(RC_t *rc) {
    USART1_FLAGS = USART_FLG_ERR_M;
    uint32_t guard = 16U;
    while ((USART1_FLAGS & USART_FLG_RXNE) && (guard-- > 0U)) {
        (void)USART1_RXDATA;
    }
    s_ring_head    = 0U;
    s_ring_tail    = 0U;
    s_ring_err     = 0U;
    rc->idx        = 0U;
    rc->rx_errors  = 0U;
    rc->bad_frames = 0U;
}

/* Вызывать в горячих точках (SPI, DShot300, UART0): забирает байт за ~10 тактов (~0.3 мкс) */
RAM_FUNC void rc_rx_pump(void) {
    if (!s_rc_ready) return;
    uint32_t flg = USART1_FLAGS;
    if (flg & USART_FLG_RXNE) {
        uint8_t  b   = (uint8_t)USART1_RXDATA;
        uint32_t nxt = (s_ring_head + 1U) & RC_RING_MASK;
        if (nxt != s_ring_tail) {
            s_ring_b[s_ring_head] = b;
            s_ring_t[s_ring_head] = time_us();
            s_ring_head           = nxt;
        } else {
            s_ring_err++;
        }
    }
    if (flg & USART_FLG_ERR_M) {
        USART1_FLAGS = (flg & USART_FLG_ERR_M);
        s_ring_err++;
    }
}

RAM_FUNC void rc_feed_byte(RC_t *rc, uint8_t b, uint32_t now_us) {
    if ((rc->idx > 0U) && ((now_us - rc->last_byte_us) > RC_FRAME_GAP_US)) {
        rc->idx = 0U;
    }
    rc->last_byte_us = now_us;

    if (rc->idx == 0U) {
        if (b == IBUS_HDR0) rc->buf[rc->idx++] = b;
        return;
    }
    if (rc->idx == 1U) {
        if (b == IBUS_HDR1) rc->buf[rc->idx++] = b;
        else                rc->idx = (b == IBUS_HDR0) ? 1U : 0U;
        return;
    }

    rc->buf[rc->idx++] = b;
    if (rc->idx < IBUS_LEN) return;

    rc->idx = 0U;
    uint16_t sum = 0U;
    for (uint32_t i = 0U; i < 30U; i++) sum = (uint16_t)(sum + rc->buf[i]);
    uint16_t calc_chk = (uint16_t)(0xFFFFU - sum);
    uint16_t pkt_chk  = (uint16_t)rc->buf[30] | ((uint16_t)rc->buf[31] << 8U);

    if (calc_chk != pkt_chk) {
        rc->bad_frames++;
        return;
    }

    uint16_t tmp[RC_CHANNELS];
    for (uint32_t i = 0U; i < RC_CHANNELS; i++) {
        uint32_t off = 2U + (i * 2U);
        tmp[i] = (uint16_t)rc->buf[off] | ((uint16_t)rc->buf[off + 1U] << 8U);
    }

    if (tmp[RC_CH_THR] < 950U || tmp[RC_CH_THR] > 2100U ||
        tmp[RC_CH_ARM] < 850U || tmp[RC_CH_ARM] > 2150U) {
        rc->bad_frames++;
        return;
    }
    for (uint32_t i = 0U; i < 4U; i++) {
        if (tmp[i] < 850U || tmp[i] > 2150U) {
            rc->bad_frames++;
            return;
        }
    }

    for (uint32_t i = 0U; i < RC_CHANNELS; i++) {
        uint16_t v = tmp[i];
        if (v < 1000U) v = 1000U;
        if (v > 2000U) v = 2000U;
        rc->ch[i] = v;
    }

    rc->last_pkt_us   = now_us;
    rc->frame_valid   = true;
    rc->pkt_count++;
}

RAM_FUNC void rc_poll(RC_t *rc) {
    rc_rx_pump();

    if (s_ring_err > 0U) {
        rc->rx_errors += s_ring_err;
        s_ring_err     = 0U;
        rc->idx        = 0U;
    }

    uint32_t limit = 32U;
    while ((s_ring_tail != s_ring_head) && (limit-- > 0U)) {
        uint8_t  b = s_ring_b[s_ring_tail];
        uint32_t t = s_ring_t[s_ring_tail];
        s_ring_tail = (s_ring_tail + 1U) & RC_RING_MASK;
        rc_feed_byte(rc, b, t);
        rc_rx_pump();
    }
}

RAM_FUNC void rc_update_500hz(RC_t *rc, uint32_t now_us) {
    /* Once expired, only another accepted frame can restore freshness. */
    if (now_us - rc->last_pkt_us >= RC_TIMEOUT_US) rc->frame_valid = false;
    rc->link_ok = rc->frame_valid;
    if (!rc->link_ok) {
        rc->thr_us     = ESC_US_STOP;
        rc->roll_norm  = 0;
        rc->pitch_norm = 0;
        rc->yaw_norm   = 0;
        return;
    }

    uint16_t sw_mode = rc->ch[RC_CH_MODE];
    if      (sw_mode >= RC_SW_HIGH_US) rc->acro_sw = true;
    else if (sw_mode <= RC_SW_LOW_US)  rc->acro_sw = false;

    uint16_t raw_t = rc->ch[RC_CH_THR];
    if (raw_t <= RC_THR_ZERO_US) {
        rc->thr_us = ESC_US_IDLE;
    } else {
        uint32_t span = (uint32_t)(raw_t - RC_THR_ZERO_US);
        uint32_t us   = ESC_US_IDLE + (span * (ESC_US_MAX_PILOT - ESC_US_IDLE)) / (2000UL - RC_THR_ZERO_US);
        if (us > ESC_US_MAX_PILOT) us = ESC_US_MAX_PILOT;
        rc->thr_us = (uint16_t)us;
    }

    rc->roll_norm  = stick_norm_q16(rc->ch[RC_CH_ROLL],  RC_DEADBAND_US)     * RC_ROLL_SIGN;
    rc->pitch_norm = stick_norm_q16(rc->ch[RC_CH_PITCH], RC_DEADBAND_US)     * RC_PITCH_SIGN;
    rc->yaw_norm   = stick_norm_q16(rc->ch[RC_CH_YAW],   RC_YAW_DEADBAND_US) * RC_YAW_SIGN;
}
