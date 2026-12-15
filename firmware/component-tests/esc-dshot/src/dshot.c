/* SPDX-License-Identifier: GPL-3.0-only */
/** @file dshot.c
 * @brief Unidirectional DShot300, adapted from Bearflight v4.6 esc.c.
 * @author dxstortedkid
 */
#include "dshot.h"

static void pack(uint16_t frames[MOTOR_COUNT], unsigned motor, uint16_t payload)
{
    for (unsigned i = 0; i < MOTOR_COUNT; ++i)
    {
        frames[i] = 0;
    }
    if (motor < 1 || motor > MOTOR_COUNT)
    {
        return;
    }
    uint16_t crc = (payload ^ (payload >> 4) ^ (payload >> 8)) & 0x0f;
    frames[motor - 1] = (payload << 4) | crc;
}

void dshot_beep_frames(uint16_t frames[MOTOR_COUNT], unsigned motor)
{
    /* BLHeli_S command 3 requires the telemetry bit. */
    pack(frames, motor, (3U << 1) | 1U);
}

void dshot_frames(uint16_t frames[MOTOR_COUNT], unsigned motor, unsigned level_us)
{
    if (level_us < IDLE_US || level_us > LIMIT_US)
    {
        pack(frames, motor, 0);
        return;
    }
    /* Preserve v4.6's idle rounding and linear interpolation. Telemetry bit is zero. */
    const unsigned idle = 48 + ((IDLE_US - 1000) * 1999 + 500) / 1000;
    unsigned value = idle + (level_us - IDLE_US) * (2047 - idle) / (2000 - IDLE_US);
    pack(frames, motor, value << 1);
}

#if ESC_OUTPUT
#include "elbear_pins.h"
#include "mik32_hal_pcc.h"

#define OUTPUTS (ELBEAR_D3_PIN | ELBEAR_D5_PIN | ELBEAR_D6_PIN | ELBEAR_D9_NSS0IN_PIN)
_Static_assert(ELBEAR_D3_PIN == 1 && ELBEAR_D5_PIN == 2 && ELBEAR_D6_PIN == 4 &&
                   ELBEAR_D9_NSS0IN_PIN == 8,
               "Parallel transmitter requires P0.0 through P0.3 in motor order");

bool dshot_init(void)
{
    __HAL_PCC_GPIO_1_CLK_ENABLE();
    GPIO_0->CLEAR = OUTPUTS;
    GPIO_1->CLEAR = ELBEAR_SEL_NSS0_PIN;
    GPIO_InitTypeDef gpio = {.Pin = OUTPUTS,
                             .Mode = HAL_GPIO_MODE_GPIO_OUTPUT,
                             .Pull = HAL_GPIO_PULL_DOWN,
                             .DS = HAL_GPIO_DS_8MA};
    if (HAL_GPIO_Init(GPIO_0, &gpio) != HAL_OK)
    {
        return false;
    }
    gpio.Pin = ELBEAR_SEL_NSS0_PIN;
    return HAL_GPIO_Init(ELBEAR_SEL_NSS0_PORT, &gpio) == HAL_OK;
}

/** Drive all four channels together. Timing constants are specific to 32 MHz SCR1. */
__attribute__((section(".ram_text"), noinline)) void dshot_send(const uint16_t frames[MOTOR_COUNT])
{
    uint32_t zero[16];
    for (unsigned i = 0; i < 16; ++i)
    {
        uint32_t mask = 0;
        for (unsigned m = 0; m < MOTOR_COUNT; ++m)
        {
            if (!(frames[m] & (0x8000U >> i)))
            {
                mask |= 1U << m;
            }
        }
        zero[i] = mask;
    }

    uint32_t saved;
    __asm__ volatile("csrrci %0, mstatus, 8" : "=r"(saved)::"memory");
    for (unsigned i = 0; i < 16; ++i)
    {
        uint32_t a = 7, b = 10, c = 6;
        __asm__ volatile("sw %[all], 0(%[gpio])\n\t"
                         "1: addi %[a], %[a], -1\n\t bnez %[a], 1b\n\t"
                         "sw %[early], 4(%[gpio])\n\t"
                         "2: addi %[b], %[b], -1\n\t bnez %[b], 2b\n\t"
                         "sw %[all], 4(%[gpio])\n\t"
                         "3: addi %[c], %[c], -1\n\t bnez %[c], 3b\n\t"
                         : [a] "+&r"(a), [b] "+&r"(b), [c] "+&r"(c)
                         : [gpio] "r"(GPIO_0), [all] "r"(OUTPUTS), [early] "r"(zero[i])
                         : "memory");
    }
    __asm__ volatile("csrw mstatus, %0" : : "r"(saved) : "memory");
}
#endif
