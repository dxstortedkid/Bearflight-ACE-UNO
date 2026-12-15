/* SPDX-License-Identifier: GPL-3.0-only */
/**
 * @file main.c
 * @brief Standalone user LED check for Elbear ACE UNO rev. 1.1.0.
 * @author dxstortedkid
 */
#include "mik32_hal.h"
#include "elbear_pins.h"
#include "mik32_hal_pcc.h"

#define BLINK_INTERVAL_MS 500U

int main(void)
{
    __HAL_PCC_PAD_CONFIG_CLK_ENABLE();
    __HAL_PCC_GPIO_2_CLK_ENABLE();

    GPIO_InitTypeDef led = {
        .Pin = ELBEAR_LED_PIN,
        .Mode = HAL_GPIO_MODE_GPIO_OUTPUT,
        .Pull = HAL_GPIO_PULL_NONE,
    };
    if (HAL_GPIO_Init(ELBEAR_LED_PORT, &led) != HAL_OK)
    {
        return 1;
    }

    for (;;)
    {
        HAL_GPIO_TogglePin(ELBEAR_LED_PORT, ELBEAR_LED_PIN);
        HAL_DelayMs(BLINK_INTERVAL_MS);
    }
}
