/* SPDX-License-Identifier: GPL-3.0-only */
/* Private MIK32 Amur register map for the direct-access drivers. */
#pragma once
#include <stdint.h>

#define __IO volatile
#define __I  volatile const
#define __O  volatile

/* === Power Manager & WakeUp (0x00050000 / 0x00060000) === */
#define PM_DIV_AHB       (*(__IO uint32_t *)(0x00050000UL))
#define PM_DIV_APB_M     (*(__IO uint32_t *)(0x00050004UL))
#define PM_DIV_APB_P     (*(__IO uint32_t *)(0x00050008UL))
#define PM_CLK_APB_M_SET (*(__IO uint32_t *)(0x00050014UL))
#define PM_CLK_APB_P_SET (*(__IO uint32_t *)(0x0005001CUL))
#define PM_AHB_MUX       (*(__IO uint32_t *)(0x00050024UL))
#define PM_WDT_CLK_MUX   (*(__IO uint32_t *)(0x00050028UL))
#define PM_TIMER_CFG     (*(__IO uint32_t *)(0x00050030UL))
#define PM_FREQ_STATUS   (*(__I uint32_t *)(0x00050038UL))
#define WU_CLOCKS_SYS    (*(__IO uint32_t *)(0x00060014UL))

#define PM_FREQ_OSC32M_M (1UL << 3U)

#define PM_CLK_WDT_M     (1UL << 0U)
#define PM_CLK_USART0_M  (1UL << 1U)
#define PM_CLK_USART1_M  (1UL << 2U)
#define PM_CLK_TIM32_1_M (1UL << 6U)
#define PM_CLK_SPI1_M    (1UL << 9U)
#define PM_CLK_GPIO0_M   (1UL << 12U)
#define PM_CLK_GPIO1_M   (1UL << 13U)
#define PM_CLK_GPIO2_M   (1UL << 14U)

/* === PAD_CONFIG (0x00050C00) === */
#define PAD0_CFG  (*(__IO uint32_t *)(0x00050C00UL))
#define PAD0_DS   (*(__IO uint32_t *)(0x00050C04UL))
#define PAD0_PUPD (*(__IO uint32_t *)(0x00050C08UL))
#define PAD1_CFG  (*(__IO uint32_t *)(0x00050C0CUL))
#define PAD1_DS   (*(__IO uint32_t *)(0x00050C10UL))
#define PAD1_PUPD (*(__IO uint32_t *)(0x00050C14UL))
#define PAD2_CFG  (*(__IO uint32_t *)(0x00050C18UL))

/* === GPIO_0 / GPIO_1 / GPIO_2 === */
#define GPIO0_BASE_ADDR (0x00084000UL)
#define GPIO0_SET_STATE (*(__IO uint32_t *)(0x00084000UL))
#define GPIO0_CLEAR     (*(__IO uint32_t *)(0x00084004UL))
#define GPIO0_DIR_OUT   (*(__IO uint32_t *)(0x00084008UL))

#define GPIO1_SET_STATE (*(__IO uint32_t *)(0x00084400UL))
#define GPIO1_CLEAR     (*(__IO uint32_t *)(0x00084404UL))
#define GPIO1_DIR_OUT   (*(__IO uint32_t *)(0x00084408UL))

#define GPIO2_SET_STATE (*(__IO uint32_t *)(0x00084800UL))
#define GPIO2_CLEAR     (*(__IO uint32_t *)(0x00084804UL))
#define GPIO2_DIR_OUT   (*(__IO uint32_t *)(0x00084808UL))
#define GPIO2_OUTPUT    (*(__IO uint32_t *)(0x00084810UL))

/* USART_0 */
#define USART0_CTRL1   (*(__IO uint32_t *)(0x00081400UL))
#define USART0_DIVIDER (*(__IO uint32_t *)(0x0008140CUL))
#define USART0_FLAGS   (*(__IO uint32_t *)(0x0008141CUL))
#define USART0_RXDATA  (*(__I uint32_t *)(0x00081424UL))
#define USART0_TXDATA  (*(__IO uint32_t *)(0x00081428UL))

/* USART_1 */
#define USART1_CTRL1   (*(__IO uint32_t *)(0x00081800UL))
#define USART1_DIVIDER (*(__IO uint32_t *)(0x0008180CUL))
#define USART1_FLAGS   (*(__IO uint32_t *)(0x0008181CUL))
#define USART1_RXDATA  (*(__I uint32_t *)(0x00081824UL))
#define USART1_TXDATA  (*(__IO uint32_t *)(0x00081828UL))

/* SCR1 timer */
#define SCR1_TIMER_CTRL (*(__IO uint32_t *)(0x00490000UL))
#define SCR1_TIMER_DIV  (*(__IO uint32_t *)(0x00490004UL))
#define SCR1_MTIME      (*(__IO uint32_t *)(0x00490008UL))

/* SPI_1 */
typedef struct
{
    __IO uint32_t CONFIG;
    __I uint32_t STATUS;
    __O uint32_t INT_ENABLE;
    __O uint32_t INT_DISABLE;
    __I uint32_t INT_MASK;
    __IO uint32_t ENABLE;
    __IO uint32_t DELAY;
    __O uint32_t TXDATA;
    __I uint32_t RXDATA;
    __IO uint32_t SIC;
    __IO uint32_t TX_THR;
} SPI_Regs_t;
#define SPI1 ((SPI_Regs_t *)0x00083400UL)

/* TIMER32_1 */
typedef struct
{
    __IO uint32_t CNTRL;
    __IO uint32_t OCR;
    __IO uint32_t ICR;
    uint32_t RESERVED;
} TIM32_Ch_t;

typedef struct
{
    __IO uint32_t VALUE;
    __IO uint32_t TOP;
    __IO uint32_t PRESCALE;
    __IO uint32_t CONTROL;
    __IO uint32_t ENABLE;
    __IO uint32_t INT_MASK;
    __IO uint32_t INT_CLEAR;
    __I uint32_t INT_FLAG;
    uint32_t RESERVED[24];
    TIM32_Ch_t CH[4];
} TIM32_Regs_t;
#define TIM32_1 ((TIM32_Regs_t *)0x00082800UL)
