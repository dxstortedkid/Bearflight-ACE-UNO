/* SPDX-License-Identifier: GPL-3.0-only */
/** Receiver interface. PlatformIO links exactly one implementation. */
#ifndef RC_H
#define RC_H

#include <stdbool.h>
#include "tune_cfg.h"

typedef struct
{
    uint16_t ch[RC_CHANNELS];
    uint16_t thr_us;
    q16_t roll_norm;
    q16_t pitch_norm;
    q16_t yaw_norm;

    bool acro_sw;
    bool link_ok;
    bool frame_valid;

    uint32_t last_pkt_us;
    uint32_t pkt_count;
    uint32_t bad_frames;
    uint32_t rx_errors;

    uint8_t buf[32];
    uint8_t idx;
    uint32_t last_byte_us;
} RC_t;

/** True when the image includes the physical receiver driver, regardless of link state. */
bool rc_enabled(void);
void rc_init(RC_t *rc, uint32_t baud_div);
void rc_flush_rx(RC_t *rc);
RAM_FUNC void rc_rx_pump(void);
RAM_FUNC void rc_poll(RC_t *rc);
RAM_FUNC void rc_feed_byte(RC_t *rc, uint8_t b, uint32_t now_us);
RAM_FUNC void rc_update_500hz(RC_t *rc, uint32_t now_us);

#endif /* RC_H */
