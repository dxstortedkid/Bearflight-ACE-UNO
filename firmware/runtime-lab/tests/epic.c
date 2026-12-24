/* SPDX-License-Identifier: GPL-3.0-only */
#include "deadline.h"
#include "epic_lab.h"
#include <assert.h>
#include <stdio.h>

_Static_assert(LAB_GPIO == 32 && LAB_UART == 2 && LAB_D2 == 4, "MIK32V2 lab routing");
_Static_assert(LAB_ENTRY_LIMIT == 8, "Update the enumeration if the trial budget changes");

static void mux_test(void)
{
    uint32_t shadow = 0;
    assert(lab_route(&shadow, LAB_D2_LINE, 1));
    assert(shadow == 0x100U);
    /* A read of LINE_MUX would lose D2 when adding a low-byte route. */
    assert(lab_route(&shadow, 0, 3));
    assert(shadow == 0x103U);
    for (unsigned line = 0; line < 8; ++line)
    {
        for (unsigned mux = 0; mux <= 10; ++mux)
        {
            uint32_t before = shadow;
            assert(lab_route(&shadow, line, mux));
            for (unsigned i = 0; i < 8; ++i)
                assert(((shadow >> (4 * i)) & 15U) ==
                       (i == line ? mux : (before >> (4 * i)) & 15U));
        }
    }
    uint32_t before = shadow;
    assert(!lab_route(&shadow, 8, 0) && !lab_route(&shadow, 7, 11) && shadow == before);
}

/* Compare bitset accounting to independent per-source occurrence counts. Each
 * register block records the writes for one entry; no silicon timing is assumed. */
static void sequence(unsigned code)
{
    LabEpic s = {.enabled = LAB_SOURCES};
    unsigned tx = 0, edges = 0, both = 0, empty = 0;
    for (unsigned step = 1; step <= LAB_ENTRY_LIMIT; ++step, code >>= 2)
    {
        bool service_tx = (code & 1U) && tx < 3;
        bool service_gpio = (code & 2U) && edges < 3;
        unsigned ack = (service_tx ? 2U : 0U) | (service_gpio ? 32U : 0U);
        unsigned mask = (service_tx && tx == 2 ? 2U : 0U) | (service_gpio && edges == 2 ? 32U : 0U);
        tx += service_tx;
        edges += service_gpio;
        both += service_tx && service_gpio;
        empty += !service_tx && !service_gpio;

        /* Add unrelated active sources and an unrelated GPIO latch to every snapshot. */
        EPIC_TypeDef epic = {.RAW_STATUS = 0x80100000U | ((code & 1U) << 1) | ((code & 2U) << 4)};
        GPIO_IRQ_TypeDef gpio = {.INTERRUPT = 0x84U};
        UART_TypeDef uart = {.CONTROL1 = 0x89U};
        bool keep = lab_dispatch(&s, &epic, &gpio, &uart);
        assert(keep == (step < 8));
        assert(s.entries == step && s.peak == step);
        assert(s.tx == tx && s.edges == edges && s.both == both && s.empty == empty);
        assert(s.enabled == ((tx < 3 ? 2U : 0U) | (edges < 3 ? 32U : 0U)));
        assert(epic.CLEAR == ack && epic.MASK_LEVEL_CLEAR == mask);
        assert(gpio.CLEAR == (service_gpio ? 4U : 0U));
        assert(uart.CONTROL1 == (service_tx ? 9U : 0x89U));
    }
}

/* Worst-case arbitration: repeatedly deliver a level before allowing a due
 * timer or foreground step. Time here is an ordering model, not an MCU estimate. */
static void storm(bool ignore_mask)
{
    LabEpic s = {.enabled = LAB_SOURCES, .hold_tx = true};
    EPIC_TypeDef epic = {0};
    GPIO_IRQ_TypeDef gpio = {0};
    UART_TypeDef uart = {.CONTROL1 = UART_CONTROL1_TXEIE_M};
    LabDeadline d = {.next_us = 2000};
    bool meie = true;
    uint32_t enabled = LAB_SOURCES, seen = 0;
    for (unsigned tick = 1; tick <= 1000; ++tick)
    {
        /* A new independent D2 event on every timer deadline. */
        gpio.INTERRUPT = LAB_D2;
        epic.RAW_STATUS = LAB_GPIO | LAB_UART;
        unsigned attempts = 0;
        while (meie && (epic.RAW_STATUS & enabled))
        {
            assert(++attempts <= 8);
            epic.MASK_LEVEL_CLEAR = gpio.CLEAR = 0;
            meie = lab_dispatch(&s, &epic, &gpio, &uart);
            if (!ignore_mask)
                enabled &= ~epic.MASK_LEVEL_CLEAR;
            gpio.INTERRUPT &= ~gpio.CLEAR;
            if (!gpio.INTERRUPT)
                epic.RAW_STATUS &= ~LAB_GPIO;
            /* EPIC acknowledgement cannot deassert a held peripheral level. */
            assert(uart.CONTROL1 & UART_CONTROL1_TXEIE_M);
        }
        assert(lab_release(&d, tick * 2000U, 2000U) == 1);
        assert(lab_consume(&seen, d.elapsed) == 1);
        lab_progress(&s);
    }
    assert(s.tx == 3 && s.both == 1 && seen == 1000);
    if (ignore_mask)
        assert(!meie && s.peak == 8 && s.empty == 5 && s.edges == 1);
    else
        assert(meie && s.peak == 3 && s.empty == 0 && s.edges == 1000);
    printf("mask=%s peak=%u tx=%u edges=%u empty=%u foreground=%u\n",
           ignore_mask ? "ignored" : "effective", s.peak, s.tx, s.edges, s.empty, seen);
}

int main(void)
{
    mux_test();
    for (unsigned code = 0; code < 65536; ++code)
        sequence(code);
    LabEpic s = {.enabled = LAB_SOURCES};
    EPIC_TypeDef epic = {.RAW_STATUS = LAB_GPIO};
    GPIO_IRQ_TypeDef gpio = {.INTERRUPT = 1};
    UART_TypeDef uart = {0};
    assert(lab_dispatch(&s, &epic, &gpio, &uart));
    assert(s.no_latch == 1 && !s.edges && !gpio.CLEAR);
    storm(false);
    storm(true);
    puts("PASS: 65536 external IRQ sequences, GPIO routing and missing latch");
}
