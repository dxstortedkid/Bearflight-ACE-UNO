/* SPDX-License-Identifier: GPL-3.0-only */
#include "crsf_lab.h"
#include "foreground.h"
#include <assert.h>
#include <stdio.h>

/* One microsecond is 252 ticks: exact 8N1 intervals at both peer rates. */
enum
{
    US = 252,
    READ = 2 * US,
    MASK = 160 * US / 3,
    BYTES = 52
};

typedef struct
{
    unsigned overrun, dropped, queued;
} Counts;

/* Initially empty RXDATA. Retain the older byte on collision, including ties.
 * No foreground consumption during this two-frame burst. */
static Counts burst(unsigned interval, unsigned phase, unsigned blocked, unsigned capacity)
{
    Counts c = {0};
    unsigned read_at = 0;
    for (unsigned i = 0; i < BYTES; ++i)
    {
        unsigned arrival = phase + i * interval;
        if (i && arrival <= read_at)
        {
            ++c.overrun;
            continue;
        }
        read_at = (arrival < blocked ? blocked : arrival) + READ;
        if (c.queued < capacity)
            ++c.queued;
        else
            ++c.dropped;
    }
    assert(c.queued + c.overrun + c.dropped == BYTES);
    return c;
}

static void sweep(unsigned baud)
{
    const unsigned interval = 10000000U * US / baud;
    assert(interval * baud == 10000000U * US && READ < interval);
    const unsigned gaps[] = {0, 20 * US, 24 * US, 40 * US, MASK, 90 * US};
    for (unsigned i = 0; i < sizeof gaps / sizeof gaps[0]; ++i)
    {
        unsigned gap = gaps[i], failures = 0, worst = 0;
        for (unsigned phase = 0; phase < interval; ++phase)
        {
            Counts irq = burst(interval, phase, gap, 64);
            assert(!irq.dropped);
            /* Independent count of later completions through the first read. */
            unsigned end = gap + READ;
            assert(irq.overrun == (end > phase ? (end - phase) / interval : 0));
            failures += irq.overrun != 0;
            if (irq.overrun > worst)
                worst = irq.overrun;
        }
        /* DMA rearm begins at the preceding block's final RXDATA read.
         * The next byte is already partway through its wire interval. */
        Counts dma = burst(interval, interval - READ, gap, 64);
        assert((dma.overrun != 0) == (gap + 2 * READ >= 2 * interval));
        if (gap == MASK)
        {
            assert(failures == (baud == 420000 ? interval : 0));
            assert(worst == (baud == 420000 ? 2U : 0U));
            assert(dma.overrun == (baud == 420000 ? 1U : 0U));
        }
        printf("%u baud gap=%.3f us IRQ collisions=%u/%u worst=%u DMA rearm losses=%u\n", baud,
               (double)gap / US, failures, interval, worst, dma.overrun);
    }
    Counts small = burst(interval, 0, 0, 32);
    assert(!small.overrun && small.dropped == 20 && small.queued == 32);
}

static void frames(void)
{
    /* CRC fixtures computed by polynomial division with generator 0x1d5. */
    uint8_t rc[27] = {0xc8, 24, 0x16};
    for (unsigned i = 0; i < 22; ++i)
        rc[3 + i] = (uint8_t)i;
    rc[25] = 0x8d;
    assert(lab_crsf_control(rc, 26, true));
    for (unsigned bit = 0; bit < 26 * 8; ++bit)
    {
        rc[bit / 8] ^= 1U << (bit % 8);
        assert(!lab_crsf_control(rc, 26, true));
        rc[bit / 8] ^= 1U << (bit % 8);
    }
    for (unsigned size = 0; size < 26; ++size)
        assert(!lab_crsf_control(rc, size, true));
    assert(!lab_crsf_control(rc, 26, false));
    /* A valid CRC and the same length as RC must not admit another type. */
    rc[2] = 0x14;
    rc[25] = 0x67;
    bool link = lab_crsf_control(rc, 26, true);
    assert(!link);
    rc[2] = 0x16;
    rc[25] = 0x8d;

    /* Two complete frames at 420000 baud, drained together after the final read.
     * Timestamp the last byte on the wire, never the parser invocation. */
    Counts full = burst(6000, 6000, 0, 64);
    assert(full.queued == BYTES && !full.overrun && !full.dropped);
    LabInput input = {0};
    uint64_t end1 = 26 * 6000 / US, end2 = 52 * 6000 / US;
    uint64_t now = end2 + READ / US;
    bool valid = lab_crsf_control(rc, 26, true);
    assert(!lab_observe(&input, now, valid, 1, end1, 500));
    assert(lab_observe(&input, now, valid, 2, end2, 500));
    rc[25] ^= 1;
    assert(!lab_observe(&input, now + 10, lab_crsf_control(rc, 26, true), 3, now, 500));
    assert(!lab_observe(&input, end2 + 500, link, 4, end2 + 500, 500));
    assert(!input.fresh && input.sequence == 2 && input.expires_us == end2 + 500);

    /* A longer payload must pass CRC over the extension too. */
    rc[1] = 25;
    rc[25] = 22;
    rc[26] = 0x3e;
    assert(lab_crsf_control(rc, 27, true));
    rc[25] ^= 1;
    assert(!lab_crsf_control(rc, 27, true));
}

int main(void)
{
    sweep(115200);
    sweep(420000);
    frames();
    puts("PASS: RX service, queue capacity, CRSF integrity and original arrival age");
}
