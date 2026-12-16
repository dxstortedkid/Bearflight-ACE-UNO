/* SPDX-License-Identifier: GPL-3.0-only */
/** @file main.c
 * @brief Receive-only i-BUS monitor: D7 input, USB serial console.
 * @author dxstortedkid
 */
#include "elbear_clock.h"
#include "elbear_pins.h"
#include "ibus.h"
#include "mik32_hal_usart.h"

static ibus_t rx;
static uint32_t now_ms, last_tick, last_byte, uart_errors, received, cycles_ms;

static uint32_t cycles(void)
{
    uint32_t count;
    __asm__ volatile("csrr %0, mcycle" : "=r"(count));
    return count;
}

static void poll_receiver(void)
{
    uint32_t now = cycles();
    while (now - last_tick >= cycles_ms)
    {
        last_tick += cycles_ms;
        ++now_ms;
    }
    ibus_expire(&rx, now_ms);
    if (rx.used && now - last_byte > 3U * cycles_ms)
    {
        ibus_discard(&rx);
    }
    uint32_t flags = UART_1->FLAGS;
    uint32_t errors =
        flags & (UART_FLAGS_PE_M | UART_FLAGS_FE_M | UART_FLAGS_NF_M | UART_FLAGS_ORE_M);
    if (errors)
    {
        if (flags & UART_FLAGS_RXNE_M)
        {
            (void)UART_1->RXDATA;
        }
        UART_1->FLAGS = errors;
        ++uart_errors;
        ibus_discard(&rx);
    }
    else if (flags & UART_FLAGS_RXNE_M)
    {
        last_byte = now;
        ++received;
        ibus_feed(&rx, UART_1->RXDATA, now_ms);
    }
}

/* Keep servicing D7 during USB output, including long channel reports. */
static void text(const char *s)
{
    while (*s)
    {
        do
        {
            poll_receiver();
        } while (!(UART_0->FLAGS & UART_FLAGS_TXE_M));
        UART_0->TXDATA = *s++;
    }
}

static void number(uint32_t n)
{
    char buf[11] = {0};
    char *start = buf + 10;
    do
    {
        *--start = '0' + n % 10;
        n /= 10;
    } while (n);
    text(start);
}

static void report(uint32_t fps)
{
    /* UART output can span several new frames. Print one consistent snapshot. */
    const ibus_t snapshot = rx;
    const uint32_t bytes = received, errors = uart_errors;
    text(snapshot.fresh ? "DATA" : snapshot.valid ? "STALE" : "WAIT");
    text(" fps=");
    number(fps);
    text(" bytes=");
    number(bytes);
    text(" valid=");
    number(snapshot.valid);
    text(" checksum=");
    number(snapshot.bad_checksum);
    text(" gaps=");
    number(snapshot.gaps);
    text(" uart=");
    number(errors);
    text("\r\n");
    if (snapshot.fresh)
    {
        for (unsigned i = 0; i < IBUS_CHANNELS; ++i)
        {
            text("CH");
            number(i + 1);
            text("=");
            number(snapshot.channel[i]);
            text(i == 6 || i == IBUS_CHANNELS - 1 ? "\r\n" : " ");
        }
    }
}

int main(void)
{
    __HAL_PCC_PAD_CONFIG_CLK_ENABLE();
    __HAL_PCC_GPIO_0_CLK_ENABLE();
    __HAL_PCC_GPIO_1_CLK_ENABLE();
    USART_HandleTypeDef console = {.Instance = UART_0,
                                   .transmitting = Enable,
                                   .receiving = Enable,
                                   .frame = Frame_8bit,
                                   .stop_bit = StopBit_1,
                                   .mode = Asynchronous_Mode,
                                   .baudrate = 115200U};
    USART_HandleTypeDef input = console;
    input.Instance = UART_1;
    input.transmitting = Disable;
    if (HAL_USART_Init(&console) != HAL_OK || HAL_USART_Init(&input) != HAL_OK ||
        HAL_GPIO_PinConfig(ELBEAR_D7_PORT, ELBEAR_D7_PIN, HAL_GPIO_MODE_SERIAL, HAL_GPIO_PULL_UP,
                           HAL_GPIO_DS_2MA) != HAL_OK)
    {
        return 1;
    }
    elbear_clock_info_t clk = elbear_clock_read();
    cycles_ms = clk.nominal_hz / clk.ahb_div / 1000U;
    if (!cycles_ms)
    {
        return 1;
    }
    last_tick = cycles();
    uint32_t second = 0, prior = 0, fps = 0, printed = 0;
    bool stream = true;
    for (;;)
    {
        poll_receiver();
        if (now_ms - second >= 1000)
        {
            fps = rx.valid - prior;
            prior = rx.valid;
            second = now_ms;
        }
        char c = HAL_USART_RXNE_ReadFlag(&console) ? HAL_USART_ReadByte(&console) : 0;
        if (c == '?')
        {
            text("i-BUS D7 115200 8N1 | i report | s stream | r reset statistics\r\n");
        }
        if (c == 's')
        {
            stream = !stream;
            text(stream ? "Stream ON\r\n" : "Stream OFF\r\n");
        }
        if (c == 'r')
        {
            rx = (ibus_t){0};
            prior = fps = uart_errors = received = 0;
            second = now_ms;
            text("Statistics reset\r\n");
        }
        if (c == 'i' || (stream && now_ms - printed >= 250))
        {
            printed = now_ms;
            report(fps);
        }
    }
}
