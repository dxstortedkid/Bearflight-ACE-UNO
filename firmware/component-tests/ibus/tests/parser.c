/* SPDX-License-Identifier: GPL-3.0-only */
#include "ibus.h"
#include <assert.h>

static const uint8_t frame[] = {0x20, 0x40, 0xe8, 0x03, 0xdc, 0x05, 0xd0, 0x07, 0x4c, 0x04, 0x4d,
                                0x04, 0x4e, 0x04, 0x4f, 0x04, 0x50, 0x04, 0x51, 0x04, 0x52, 0x04,
                                0x53, 0x04, 0x54, 0x04, 0x55, 0x04, 0x56, 0x04, 0x55, 0xf9};

int main(void)
{
    ibus_t rx = {0};
    uint32_t t = UINT32_MAX - 100;
    ibus_feed(&rx, 0x20, t);
    for (unsigned i = 0; i < sizeof(frame); ++i)
    {
        ibus_feed(&rx, frame[i], t);
    }
    assert(rx.valid == 1 && rx.fresh);
    assert(rx.channel[0] == 1000 && rx.channel[1] == 1500 && rx.channel[2] == 2000);
    assert(rx.channel[13] == 1110);
    for (unsigned i = 0; i < sizeof(frame); ++i)
    {
        ibus_feed(&rx, frame[i] ^ (i == 2), t + 200);
    }
    assert(rx.bad_checksum == 1 && rx.channel[0] == 1000);
    ibus_expire(&rx, t + 349);
    assert(rx.fresh);
    ibus_expire(&rx, t + 350);
    assert(!rx.fresh);

    /* A truncated frame followed immediately by a good one must recover. */
    for (unsigned n = 2; n < sizeof(frame); ++n)
    {
        rx = (ibus_t){0};
        for (unsigned i = 0; i < n; ++i)
        {
            ibus_feed(&rx, frame[i], 0);
        }
        for (unsigned i = 0; i < sizeof(frame); ++i)
        {
            ibus_feed(&rx, frame[i], 1);
        }
        assert(rx.valid == 1 && rx.channel[13] == 1110);
    }
}
