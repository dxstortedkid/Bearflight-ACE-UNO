/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "mik32_regs.h"
#include "user_config.h"

/* Direct-register pin indices, checked against the BSP masks in board.c. */
#define PIN_IBUS_RX     8U     /* P1.8, D7 */
#define PIN_BMP_CSB     9U     /* P1.9, D8 */
#define PIN_SEL_NSS0_D9 10U    /* P1.10, D9 routing switch */
#define PIN_LED_STATUS  7U     /* P2.7 */
#define ESC_PINS_MASK   0x0FUL /* P0.0-3, D3/D5/D6/D9 */

#if CFG_MPU_CS_ON_D8
#define MPU_CS_PIN      PIN_BMP_CSB
#define MPU_CS_PAD_CFG  PAD1_CFG
#define MPU_CS_PAD_PUPD PAD1_PUPD
#define MPU_CS_PAD_DS   PAD1_DS
#define MPU_CS_GPIO_SET GPIO1_SET_STATE
#define MPU_CS_GPIO_CLR GPIO1_CLEAR
#define MPU_CS_GPIO_OUT GPIO1_DIR_OUT
#define MPU_CS_CLK_M    PM_CLK_GPIO1_M
#else
#define MPU_CS_PIN      8U /* P0.8, D4 */
#define MPU_CS_PAD_CFG  PAD0_CFG
#define MPU_CS_PAD_PUPD PAD0_PUPD
#define MPU_CS_PAD_DS   PAD0_DS
#define MPU_CS_GPIO_SET GPIO0_SET_STATE
#define MPU_CS_GPIO_CLR GPIO0_CLEAR
#define MPU_CS_GPIO_OUT GPIO0_DIR_OUT
#define MPU_CS_CLK_M    PM_CLK_GPIO0_M
#endif
