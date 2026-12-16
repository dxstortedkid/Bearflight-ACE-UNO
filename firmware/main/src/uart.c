/**
 * @file uart.c
 * @brief Реализация неблокирующего USART_0 для К1948ВК018.
 */
#include "uart.h"
#include "hal/mik32_regs.h"
#include "rc.h"

#define UART_BUF_SZ   (512U)
#define UART_BUF_MASK (UART_BUF_SZ - 1U)

static char     s_tx[UART_BUF_SZ];
static uint32_t s_head = 0U;
static uint32_t s_tail = 0U;

void uart_init(uint32_t baud_div) {
    PM_CLK_APB_P_SET = PM_CLK_USART0_M;
    PAD0_CFG   = (PAD0_CFG & ~(0x0FUL << 10U)) | (0x05UL << 10U);
    PAD0_PUPD |= (0x01UL << 10U);

    USART0_CTRL1   = 0UL;
    USART0_DIVIDER = baud_div;
    USART0_CTRL1   = (1UL << 3U) | (1UL << 2U) | (1UL << 0U);
    while ((USART0_FLAGS & ((1UL << 22U) | (1UL << 21U))) != ((1UL << 22U) | (1UL << 21U))) {}
}

void uart_putc(char c) {
    uint32_t nxt = (s_head + 1U) & UART_BUF_MASK;
    if (nxt != s_tail) {
        s_tx[s_head] = c;
        s_head = nxt;
    }
}

RAM_FUNC void uart_pump(void) {
    if ((s_head != s_tail) && (USART0_FLAGS & (1UL << 7U))) {
        USART0_TXDATA = (uint8_t)s_tx[s_tail];
        s_tail = (s_tail + 1U) & UART_BUF_MASK;
    }
}

void uart_flush(void) {
    while (s_head != s_tail) { uart_pump(); rc_rx_pump(); }
}

RAM_FUNC bool uart_getc(char *ch) {
    if (!(USART0_FLAGS & (1UL << 5U))) return false;
    *ch = (char)USART0_RXDATA;
    return true;
}

void uart_puts(const char *s) {
    rc_rx_pump();
    while (*s) {
        if (*s == '\n') uart_putc('\r');
        uart_putc(*s++);
    }
}

void uart_put_int(int32_t v) {
    rc_rx_pump();
    char b[12];
    int i = 0;
    uint32_t u = (v < 0) ? (uint32_t)(-v) : (uint32_t)v;
    if (v < 0) uart_putc('-');
    if (u == 0U) { uart_putc('0'); return; }
    while (u > 0U) { b[i++] = (char)('0' + (u % 10U)); u /= 10U; }
    while (i > 0) uart_putc(b[--i]);
}

void uart_put_hex8(uint8_t v) {
    static const char hex[] = "0123456789ABCDEF";
    uart_puts("0x");
    uart_putc(hex[v >> 4]);
    uart_putc(hex[v & 0x0FU]);
}

void uart_put_q16(q16_t v) {
    rc_rx_pump();
    if (v < 0) { uart_putc('-'); v = -v; } else uart_putc('+');
    int32_t s = (int32_t)(((int64_t)v * 10 + 32768) >> 16);
    uart_put_int(s / 10);
    uart_putc('.');
    uart_putc((char)('0' + (s % 10)));
}
