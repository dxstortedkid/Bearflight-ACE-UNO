/* SPDX-License-Identifier: GPL-3.0-only */
/* Receiver-free diagnostics. No UART1, pin setup or simulated link. */
#include "rc.h"

bool rc_enabled(void)
{
    return false;
}

void rc_init(RC_t *rc, uint32_t baud_div)
{
    (void)baud_div;
    *rc = (RC_t){.thr_us = ESC_US_STOP};
    for (unsigned i = 0; i < RC_CHANNELS; ++i)
        rc->ch[i] = 1500U;
    rc->ch[RC_CH_THR] = ESC_US_STOP;
}

void rc_flush_rx(RC_t *rc)
{
    rc_init(rc, 0);
}

RAM_FUNC void rc_rx_pump(void)
{
}

RAM_FUNC void rc_poll(RC_t *rc)
{
    (void)rc;
}

RAM_FUNC void rc_feed_byte(RC_t *rc, uint8_t byte, uint32_t now_us)
{
    (void)rc;
    (void)byte;
    (void)now_us;
}

RAM_FUNC void rc_update_500hz(RC_t *rc, uint32_t now_us)
{
    (void)now_us;
    rc->link_ok = false;
    rc->frame_valid = false;
    rc->thr_us = ESC_US_STOP;
    rc->ch[RC_CH_THR] = ESC_US_STOP;
    rc->acro_sw = false;
    rc->roll_norm = rc->pitch_norm = rc->yaw_norm = 0;
}
