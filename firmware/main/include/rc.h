/**
 * @file rc.h
 * @brief Драйвер приёмника FlySky FS-A8S по протоколу i-BUS на USART_1 (P1.8 / D7).
 *        Использует 64-байтный кольцевой буфер в SRAM и сверхбыструю откачку
 *        rc_rx_pump() (~0.3 мкс), исключающую ошибки переполнения ORE (RCE = 0).
 */
#ifndef RC_H
#define RC_H

#include "hw_regs.h"
#include "tune_cfg.h"

typedef struct {
    uint16_t ch[RC_CHANNELS];
    uint16_t thr_us;
    q16_t    roll_norm;
    q16_t    pitch_norm;
    q16_t    yaw_norm;

    bool     arm_sw;
    bool     acro_sw;
    bool     link_ok;
    bool     ever_received;

    uint32_t last_pkt_us;
    uint32_t pkt_count;
    uint32_t bad_frames;
    uint32_t rx_errors;

    uint8_t  buf[32];
    uint8_t  idx;
    uint32_t last_byte_us;
} RC_t;

void          rc_init(RC_t *rc);
void          rc_flush_rx(RC_t *rc);
RAM_FUNC void rc_rx_pump(void);   /* Вычет 1 байта USART_1 в SRAM-кольцо (~10 тактов) */
RAM_FUNC void rc_poll(RC_t *rc);  /* Разбор SRAM-кольца в кадры i-BUS                 */
RAM_FUNC void rc_feed_byte(RC_t *rc, uint8_t b, uint32_t now_us);
RAM_FUNC void rc_update_500hz(RC_t *rc, uint32_t now_us);

#endif /* RC_H */
