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
    assert(rx.low[0] == 1000 && rx.high[0] == 1000);

    /* Swap CH3 and CH5 without changing the checksum. */
    for (unsigned n = 0; n < 2; ++n)
    {
        for (unsigned i = 0; i < sizeof(frame); ++i)
        {
            unsigned j = i;
            if (i == 6 || i == 7)
            {
                j += 4;
            }
            if (i == 10 || i == 11)
            {
                j -= 4;
            }
            ibus_feed(&rx, frame[n ? i : j], t + 400 + n);
        }
        assert(rx.transitions[0] == n && rx.transitions[1] == 0);
    }
    assert(rx.low[4] == 1101 && rx.high[4] == 2000);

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
