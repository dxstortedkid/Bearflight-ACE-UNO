/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "epic.h"
#include "gpio_irq.h"
#include "uart.h"

/* The lab owns both EPIC level inputs and one rising-edge GPIO latch. */
enum
{
    LAB_UART = 1U << EPIC_LINE_UART_0_S,
    LAB_GPIO = 1U << EPIC_LINE_GPIO_IRQ_S,
    LAB_SOURCES = LAB_UART | LAB_GPIO,
    LAB_D2_LINE = 2,
    LAB_D2 = 1U << LAB_D2_LINE,
    LAB_ENTRY_LIMIT = 8
};

typedef struct
{
    uint32_t enabled;
    uint32_t once, twice, burst;
    uint32_t entries, peak, empty, both, tx, edges, no_latch;
    bool hold_tx;
} LabEpic;

/** Update one mux nibble without reading LINE_MUX (MIK32V2 erratum 3.1). */
static inline bool lab_route(uint32_t *shadow, unsigned line, unsigned mux)
{
    if (line >= 8 || mux > 10)
        return false;
    unsigned shift = 4U * line;
    *shadow = (*shadow & ~(15U << shift)) | (mux << shift);
    return true;
}

/** Reset burst accounting after foreground progress with interrupts disabled. */
static inline void lab_progress(LabEpic *s)
{
    s->once = s->twice = s->burst = 0;
}

/**
 * Service one snapshot; return false to stop external IRQs until the next trial.
 * Register pointers permit the same dispatch code to run on model register blocks.
 */
static inline __attribute__((always_inline)) bool
lab_dispatch(LabEpic *s, EPIC_TypeDef *epic, GPIO_IRQ_TypeDef *gpio, UART_TypeDef *uart)
{
    uint32_t pending = epic->RAW_STATUS & s->enabled;
    ++s->entries;
    if (++s->burst > s->peak)
        s->peak = s->burst;
    if (!pending)
        ++s->empty;
    if (pending == LAB_SOURCES)
        ++s->both;

    if (pending & LAB_GPIO)
    {
        if (gpio->INTERRUPT & LAB_D2)
        {
            gpio->CLEAR = LAB_D2;
            ++s->edges;
        }
        else
            ++s->no_latch;
    }
    if (pending & LAB_UART)
    {
        /* Holding the empty transmitter request is a deliberate lab fault. */
        if (!s->hold_tx)
            uart->CONTROL1 &= ~UART_CONTROL1_TXEIE_M;
        ++s->tx;
    }

    /* A third assertion without foreground progress isolates only that source. */
    uint32_t isolate = pending & s->twice;
    s->twice |= pending & s->once;
    s->once |= pending;
    if (isolate)
    {
        s->enabled &= ~isolate;
        epic->MASK_LEVEL_CLEAR = isolate;
    }
    if (pending)
        epic->CLEAR = pending;

    /* Also contain empty/repeated traps if a peripheral mask does not take effect. */
    return s->burst < LAB_ENTRY_LIMIT;
}
