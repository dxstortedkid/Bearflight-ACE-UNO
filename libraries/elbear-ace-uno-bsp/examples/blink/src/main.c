/* SPDX-License-Identifier: GPL-3.0-only */
/**
 * @file main.c
 * @brief Standalone user LED check for Elbear ACE UNO rev. 1.1.0.
 * @author dxstortedkid
 */
#include "mik32_hal.h"
#include "mik32_hal_gpio.h"
#include "mik32_hal_pcc.h"

#define USER_LED_PORT     GPIO_2
#define USER_LED_PIN      GPIO_PIN_7
#define BLINK_INTERVAL_MS 500U

int main(void)
{
    __HAL_PCC_PAD_CONFIG_CLK_ENABLE();
    __HAL_PCC_GPIO_2_CLK_ENABLE();

    GPIO_InitTypeDef led = {
        .Pin = USER_LED_PIN,
        .Mode = HAL_GPIO_MODE_GPIO_OUTPUT,
        .Pull = HAL_GPIO_PULL_NONE,
    };
    if (HAL_GPIO_Init(USER_LED_PORT, &led) != HAL_OK)
    {
        return 1;
    }

    for (;;)
    {
        HAL_GPIO_TogglePin(USER_LED_PORT, USER_LED_PIN);
        HAL_DelayMs(BLINK_INTERVAL_MS);
    }
}
