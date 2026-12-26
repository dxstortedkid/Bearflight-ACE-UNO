/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdbool.h>
#include <stdint.h>

enum
{
    RX_CAPACITY = 64,
    RX_GAP = 256
};

/* Single core, non-nested ISR owns head; foreground owns tail. Volatile
 * accesses publish a complete slot before head and consume it before tail. */
typedef struct
{
    volatile uint32_t head, tail, dropped, errors;
    volatile uint16_t slot[RX_CAPACITY];
    bool gap;
} ConsoleRx;

extern ConsoleRx console_rx;

static inline __attribute__((always_inline)) void rx_push(ConsoleRx *rx, uint8_t c, bool error)
{
    if (error)
    {
        ++rx->errors;
        rx->gap = true;
        return;
    }
    uint32_t head = rx->head;
    if (head - rx->tail == RX_CAPACITY)
    {
        ++rx->dropped;
        rx->gap = true;
        return;
    }
    rx->slot[head % RX_CAPACITY] = c | (rx->gap ? RX_GAP : 0);
    rx->gap = false;
    rx->head = head + 1;
}

static inline uint16_t rx_pop(ConsoleRx *rx)
{
    uint32_t tail = rx->tail;
    uint16_t value = rx->slot[tail % RX_CAPACITY];
    rx->tail = tail + 1;
    return value;
}
