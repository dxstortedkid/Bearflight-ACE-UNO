/* SPDX-License-Identifier: GPL-3.0-only */
/** @file main.c
 * @brief One-shot ESC bench console for Elbear ACE UNO.
 * @author dxstortedkid
 */
#include "dshot.h"
#include "elbear_clock.h"
#include "mik32_hal_usart.h"

enum
{
    CYCLES_PER_MS = 32000U,
    PERIOD = 2 * CYCLES_PER_MS,
    PRIME = 2000 * CYCLES_PER_MS,
    READY_TIMEOUT = 5000 * CYCLES_PER_MS,
    PULSE = 1000 * CYCLES_PER_MS
};

static USART_HandleTypeDef uart = {.Instance = UART_0,
                                   .transmitting = Enable,
                                   .receiving = Enable,
                                   .frame = Frame_8bit,
                                   .stop_bit = StopBit_1,
                                   .mode = Asynchronous_Mode,
                                   .baudrate = 115200U};

static uint32_t cycles(void)
{
    uint32_t count;
    __asm__ volatile("csrr %0, mcycle" : "=r"(count));
    return count;
}

static bool clock_ok(void)
{
    elbear_clock_info_t c = elbear_clock_read();
    return c.source == ELBEAR_CLOCK_OSC32M && c.osc32m && c.nominal_hz == 32000000U &&
           c.ahb_div == 1 && c.apb_p_div == 1;
}

static void text(char *s)
{
    HAL_USART_Print(&uart, s, USART_TIMEOUT_DEFAULT);
}

static void show(unsigned motor, unsigned level)
{
    static char *const labels[] = {"None", "M1 D3", "M2 D5", "M3 D6", "M4 D9"};
    uint16_t frames[MOTOR_COUNT];
    dshot_frames(frames, motor, level);
    text(ESC_OUTPUT ? "BENCH " : "PREVIEW ");
    text(clock_ok() ? "OSC32M OK | " : "CLOCK FAULT | ");
    text(labels[motor]);
    char digits[] = " | 0000 us | planned:";
    for (int i = 6; i >= 3; --i)
    {
        digits[i] += level % 10;
        level /= 10;
    }
    text(digits);
    for (unsigned i = 0; i < MOTOR_COUNT; ++i)
    {
        char word[] = " 0000";
        for (int j = 4; j > 0; --j)
        {
            word[j] = "0123456789ABCDEF"[frames[i] & 15];
            frames[i] >>= 4;
        }
        text(word);
    }
    text("\r\n");
}

static char key(void)
{
    if (!HAL_USART_RXNE_ReadFlag(&uart))
    {
        return 0;
    }
    char c = HAL_USART_ReadByte(&uart);
    return c == '\r' || c == '\n' ? 0 : c;
}

static void send_frame(const uint16_t frames[MOTOR_COUNT])
{
#if ESC_OUTPUT
    dshot_send(frames);
#else
    (void)frames;
#endif
}

static void beep(unsigned motor)
{
    if (!motor || !clock_ok())
    {
        text("Blocked: select motor and check clock\r\n");
        return;
    }
    const uint16_t stop[MOTOR_COUNT] = {0};
    uint16_t tone[MOTOR_COUNT];
    dshot_beep_frames(tone, motor);
    /* Match v4.6's command burst, then allow the ESC to finish its tone. */
    for (unsigned i = 0; i < 165; ++i)
    {
        uint32_t t = cycles();
        if (!clock_ok())
        {
            text("Clock fault\r\n");
            return;
        }
        send_frame(i < 15 ? tone : stop);
        while (cycles() - t < PERIOD)
        {
            (void)key();
        }
    }
    text(ESC_OUTPUT ? "BEEP sent; check sound\r\n" : "BEEP preview only\r\n");
}

static void test_motor(unsigned motor, unsigned level)
{
    const uint16_t stop[MOTOR_COUNT] = {0};
    uint16_t run[MOTOR_COUNT];
    dshot_frames(run, motor, level);
    if (!motor || !clock_ok())
    {
        text("Blocked: select motor and check clock\r\n");
        return;
    }
    text("Preparing STOP frames\r\n");
    enum
    {
        PREPARING,
        READY,
        RUNNING
    } state = PREPARING;
    uint32_t start = cycles(), last = start - PERIOD;
    unsigned sent = 0;
    bool fault = false;
    for (;;)
    {
        char c = key();
        uint32_t now = cycles();
        uint32_t elapsed = now - start;
        if (state == READY && elapsed >= READY_TIMEOUT)
        {
            break;
        }
        if (c)
        {
            if (state != READY || c != 'g')
            {
                break;
            }
            state = RUNNING;
            start = now;
            elapsed = 0;
        }
        if (state == RUNNING && elapsed >= PULSE)
        {
            break;
        }
        if (now - last < PERIOD)
        {
            continue;
        }
        if (!clock_ok() || now - last >= 2U * PERIOD)
        {
            fault = true;
            break;
        }
        last += PERIOD;
        send_frame(state == RUNNING ? run : stop);
        if (state == RUNNING)
        {
            ++sent;
        }
        if (state == PREPARING && elapsed >= PRIME)
        {
            text("READY: g within 5s\r\n");
            state = READY;
            start = cycles();
        }
    }
    /* Stop before any blocking UART output, even on cancellation. */
    for (unsigned i = 0; i < 50; ++i)
    {
        uint32_t t = cycles();
        send_frame(stop);
        while (cycles() - t < PERIOD)
        {
            (void)key();
        }
    }
    text(fault  ? "STOP: clock/timing fault\r\n"
         : sent ? "STOP: pulse ended\r\n"
                : "STOP: cancelled\r\n");
}

int main(void)
{
    __HAL_PCC_PAD_CONFIG_CLK_ENABLE();
    __HAL_PCC_GPIO_0_CLK_ENABLE();
    if (HAL_USART_Init(&uart) != HAL_OK)
    {
        return 1;
    }
    unsigned motor = 0, level = IDLE_US;
#if ESC_OUTPUT
    text("[BOOT] Bearflight ESC BENCH\r\n");
    const uint16_t stop[MOTOR_COUNT] = {0};
    if (!dshot_init())
    {
        text("GPIO fault\r\n");
        return 1;
    }
    uint32_t last = cycles(), idle_frames = 0;
#else
    text("[BOOT] Bearflight ESC PREVIEW\r\n");
#endif
    for (;;)
    {
#if ESC_OUTPUT
        /* Keep ESCs at zero throttle even when powered after the board. */
        uint32_t now = cycles();
        if (now - last >= PERIOD)
        {
            last = now - last >= 2U * PERIOD ? now : last + PERIOD;
            if (clock_ok())
            {
                send_frame(stop);
                ++idle_frames;
            }
        }
#endif
        char c = key();
        if (!c)
        {
            continue;
        }
        if (c >= '1' && c <= '4')
        {
            motor = c - '0';
            level = IDLE_US;
        }
        else if (c == '+' && level < LIMIT_US)
        {
            level += STEP_US;
        }
        else if (c == '-' && level > IDLE_US)
        {
            level -= STEP_US;
        }
        else if (c == 'b')
        {
            beep(motor);
        }
        else if (c == 'a')
        {
            test_motor(motor, level);
            motor = 0;
            level = IDLE_US;
        }
        else if (c == ' ' || c == 'x')
        {
            motor = 0;
            level = IDLE_US;
        }
        else if (c == 'g')
        {
            text("Not READY: select 1-4, press a, wait for READY\r\n");
        }
        else if (c == '?' || c == 'h')
        {
            text("1-4 select | b beep | +/- level | i status\r\n"
                 "a prepare | wait for READY | g run 1s | Space/x stop\r\n");
        }
        show(motor, level);
#if ESC_OUTPUT
        if (c == 'i')
        {
            char msg[] = "Idle STOP frames: 0000000000\r\n";
            uint32_t n = idle_frames;
            for (int i = sizeof(msg) - 4; i >= (int)sizeof(msg) - 13; --i)
            {
                msg[i] += n % 10;
                n /= 10;
            }
            text(msg);
        }
#endif
    }
}
