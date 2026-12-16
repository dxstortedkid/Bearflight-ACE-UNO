/* SPDX-License-Identifier: GPL-3.0-only */
/** @file ibus.c
 * @brief FlySky i-BUS servo frames, adapted from Bearflight v4.6 rc.c.
 * @author dxstortedkid
 */
#include "ibus.h"
#include <string.h>

static uint16_t le16(const uint8_t *p)
{
    return p[0] | ((uint16_t)p[1] << 8);
}

void ibus_discard(ibus_t *rx)
{
    if (rx->used)
    {
        ++rx->gaps;
        rx->used = 0;
    }
}

void ibus_expire(ibus_t *rx, uint32_t now_ms)
{
    if (now_ms - rx->last_ms >= IBUS_STALE_MS)
    {
        rx->fresh = false;
    }
}

bool ibus_feed(ibus_t *rx, uint8_t byte, uint32_t now_ms)
{
    if (!rx->used && byte != IBUS_BYTES)
    {
        return false;
    }
    if (rx->used == 1 && byte != 0x40)
    {
        rx->used = byte == IBUS_BYTES ? 1 : 0;
        return false;
    }
    rx->frame[rx->used++] = byte;
    if (rx->used < IBUS_BYTES)
    {
        return false;
    }
    uint16_t checksum = UINT16_MAX;
    for (unsigned i = 0; i < IBUS_BYTES - 2; ++i)
    {
        checksum -= rx->frame[i];
    }
    if (checksum != le16(rx->frame + IBUS_BYTES - 2))
    {
        ++rx->bad_checksum;
        /* A lost byte can put the next header inside the rejected frame. */
        unsigned i = 1;
        while (i < IBUS_BYTES &&
               !(rx->frame[i] == IBUS_BYTES && (i + 1 == IBUS_BYTES || rx->frame[i + 1] == 0x40)))
        {
            ++i;
        }
        rx->used = IBUS_BYTES - i;
        memmove(rx->frame, rx->frame + i, rx->used);
        return false;
    }
    rx->used = 0;
    for (unsigned i = 0; i < IBUS_CHANNELS; ++i)
    {
        uint16_t value = le16(rx->frame + 2 + i * 2);
        if (rx->fresh && (i == 4 || i == 5) && (rx->channel[i] >= 1500) != (value >= 1500))
        {
            ++rx->transitions[i - 4];
        }
        rx->channel[i] = value;
        if (!rx->valid || value < rx->low[i])
        {
            rx->low[i] = value;
        }
        if (!rx->valid || value > rx->high[i])
        {
            rx->high[i] = value;
        }
    }
    ++rx->valid;
    rx->last_ms = now_ms;
    rx->fresh = true;
    return true;
}
