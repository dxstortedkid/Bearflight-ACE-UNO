/**
 * @file hw_regs.h
 * @brief Карта аппаратных регистров К1948ВК018 (MIK32 АМУР),
 *        распиновка ELBEAR ACE-UNO v1.1.0, арифметика Q16.16 и макросы SRAM.
 */
#ifndef HW_REGS_H
#define HW_REGS_H

#include <stdint.h>
#include <stdbool.h>
#include "user_config.h"

#define __IO volatile
#define __I  volatile const
#define __O  volatile

#define RAM_FUNC      __attribute__((section(".ram_text"), noinline))
#define FORCE_INLINE  __attribute__((always_inline)) static inline

/* === Арифметика фиксированной точки Q16.16 === */
typedef int32_t q16_t;
#define Q16_ONE             (65536L)
#define Q16_FROM_INT(x)     ((q16_t)((int32_t)(x) * 65536L))
#define Q16_FROM_FLOAT(x)   ((q16_t)((x) * 65536.0))
#define Q16_TO_INT(x)       ((int32_t)((x) >> 16))

FORCE_INLINE q16_t q16_mul(q16_t a, q16_t b) {
    return (q16_t)(((int64_t)a * (int64_t)b) >> 16);
}

FORCE_INLINE q16_t q16_abs(q16_t v) {
    return (v < 0) ? -v : v;
}

FORCE_INLINE q16_t q16_clamp(q16_t v, q16_t lo, q16_t hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

/* === Power Manager & WakeUp (0x00050000 / 0x00060000) === */
#define PM_DIV_AHB          (*(__IO uint32_t *)(0x00050000UL))
#define PM_DIV_APB_M        (*(__IO uint32_t *)(0x00050004UL))
#define PM_DIV_APB_P        (*(__IO uint32_t *)(0x00050008UL))
#define PM_CLK_APB_M_SET    (*(__IO uint32_t *)(0x00050014UL))
#define PM_CLK_APB_P_SET    (*(__IO uint32_t *)(0x0005001CUL))
#define PM_AHB_MUX          (*(__IO uint32_t *)(0x00050024UL))
#define PM_WDT_CLK_MUX      (*(__IO uint32_t *)(0x00050028UL))
#define PM_TIMER_CFG        (*(__IO uint32_t *)(0x00050030UL))
#define PM_FREQ_STATUS      (*(__I  uint32_t *)(0x00050038UL))
#define WU_CLOCKS_SYS       (*(__IO uint32_t *)(0x00060014UL))

#define PM_FREQ_OSC32M_M    (1UL << 3U)

#define PM_CLK_WDT_M        (1UL << 0U)
#define PM_CLK_USART0_M     (1UL << 1U)
#define PM_CLK_USART1_M     (1UL << 2U)
#define PM_CLK_TIM32_1_M    (1UL << 6U)
#define PM_CLK_SPI1_M       (1UL << 9U)
#define PM_CLK_GPIO0_M      (1UL << 12U)
#define PM_CLK_GPIO1_M      (1UL << 13U)
#define PM_CLK_GPIO2_M      (1UL << 14U)

/* === PAD_CONFIG (0x00050C00) === */
#define PAD0_CFG            (*(__IO uint32_t *)(0x00050C00UL))
#define PAD0_DS             (*(__IO uint32_t *)(0x00050C04UL))
#define PAD0_PUPD           (*(__IO uint32_t *)(0x00050C08UL))
#define PAD1_CFG            (*(__IO uint32_t *)(0x00050C0CUL))
#define PAD1_DS             (*(__IO uint32_t *)(0x00050C10UL))
#define PAD1_PUPD           (*(__IO uint32_t *)(0x00050C14UL))
#define PAD2_CFG            (*(__IO uint32_t *)(0x00050C18UL))

/* === GPIO_0 / GPIO_1 / GPIO_2 === */
#define GPIO0_BASE_ADDR     (0x00084000UL)
#define GPIO0_SET_STATE     (*(__IO uint32_t *)(0x00084000UL))
#define GPIO0_CLEAR         (*(__IO uint32_t *)(0x00084004UL))
#define GPIO0_DIR_OUT       (*(__IO uint32_t *)(0x00084008UL))

#define GPIO1_SET_STATE     (*(__IO uint32_t *)(0x00084400UL))
#define GPIO1_CLEAR         (*(__IO uint32_t *)(0x00084404UL))
#define GPIO1_DIR_OUT       (*(__IO uint32_t *)(0x00084408UL))

#define GPIO2_SET_STATE     (*(__IO uint32_t *)(0x00084800UL))
#define GPIO2_CLEAR         (*(__IO uint32_t *)(0x00084804UL))
#define GPIO2_DIR_OUT       (*(__IO uint32_t *)(0x00084808UL))
#define GPIO2_OUTPUT        (*(__IO uint32_t *)(0x00084810UL))

/* === USART_0 (0x00081400 — консоль/телеметрия, D0/D1 = P0.5/P0.6) === */
#define USART0_CTRL1        (*(__IO uint32_t *)(0x00081400UL))
#define USART0_DIVIDER      (*(__IO uint32_t *)(0x0008140CUL))
#define USART0_FLAGS        (*(__IO uint32_t *)(0x0008141CUL))
#define USART0_RXDATA       (*(__I  uint32_t *)(0x00081424UL))
#define USART0_TXDATA       (*(__IO uint32_t *)(0x00081428UL))

/* === USART_1 (0x00081800 — FlySky FS-A8S i-BUS RX, D7 = P1.8) === */
#define USART1_CTRL1        (*(__IO uint32_t *)(0x00081800UL))
#define USART1_DIVIDER      (*(__IO uint32_t *)(0x0008180CUL))
#define USART1_FLAGS        (*(__IO uint32_t *)(0x0008181CUL))
#define USART1_RXDATA       (*(__I  uint32_t *)(0x00081824UL))
#define USART1_TXDATA       (*(__IO uint32_t *)(0x00081828UL))

/* === Системный таймер ядра SCR1 (1 тик = 1 мкс) и счётчик тактов mcycle === */
#define SCR1_TIMER_CTRL     (*(__IO uint32_t *)(0x00490000UL))
#define SCR1_TIMER_DIV      (*(__IO uint32_t *)(0x00490004UL))
#define SCR1_MTIME          (*(__IO uint32_t *)(0x00490008UL))

static inline void delay_us(uint32_t us) {
    uint32_t t0 = SCR1_MTIME;
    while ((SCR1_MTIME - t0) < us) {}
}

FORCE_INLINE uint32_t rd_mcycle(void) {
    uint32_t c;
    __asm__ volatile ("csrr %0, mcycle" : "=r"(c));
    return c;
}

/* === SPI_1 (0x00083400 — GY-91: D12/D11/D13 = P1.0/P1.1/P1.2) === */
typedef struct {
    __IO uint32_t CONFIG;
    __I  uint32_t STATUS;
    __O  uint32_t INT_ENABLE;
    __O  uint32_t INT_DISABLE;
    __I  uint32_t INT_MASK;
    __IO uint32_t ENABLE;
    __IO uint32_t DELAY;
    __O  uint32_t TXDATA;
    __I  uint32_t RXDATA;
    __IO uint32_t SIC;
    __IO uint32_t TX_THR;
} SPI_Regs_t;
#define SPI1                ((SPI_Regs_t *)0x00083400UL)

/* === TIMER32_1 (0x00082800 — резервный PWM 400 Гц, D3/D5/D6/D9) === */
typedef struct {
    __IO uint32_t CNTRL;
    __IO uint32_t OCR;
    __IO uint32_t ICR;
    uint32_t      RESERVED;
} TIM32_Ch_t;

typedef struct {
    __IO uint32_t VALUE;
    __IO uint32_t TOP;
    __IO uint32_t PRESCALE;
    __IO uint32_t CONTROL;
    __IO uint32_t ENABLE;
    __IO uint32_t INT_MASK;
    __IO uint32_t INT_CLEAR;
    __I  uint32_t INT_FLAG;
    uint32_t      RESERVED[24];
    TIM32_Ch_t    CH[4];
} TIM32_Regs_t;
#define TIM32_1             ((TIM32_Regs_t *)0x00082800UL)

/* === Распиновка ELBEAR ACE-UNO v1.1.0 (JTAG не используется: P0.11..P0.15 свободны) === */
#define PIN_IBUS_RX         (8U)      /* PORT1.8  -> D7 (USART_1_RXD, AF1)         */
#define PIN_BMP_CSB         (9U)      /* PORT1.9  -> D8 (CS BMP280, GPIO)          */
#define PIN_SEL_NSS0_D9     (10U)     /* PORT1.10 -> ключ DA5 для пина D9          */
#define PIN_LED_STATUS      (7U)      /* PORT2.7  -> встроенный светодиод статуса  */
#define ESC_PINS_MASK       (0x0FUL)  /* PORT0.0..0.3 -> M1(D3)..M4(D9)            */

#if CFG_MPU_CS_ON_D8
#define MPU_CS_PIN          (9U)      /* PORT1.9 -> D8 (быстрый старт без BMP280)  */
#define MPU_CS_PAD_CFG      PAD1_CFG
#define MPU_CS_PAD_PUPD     PAD1_PUPD
#define MPU_CS_PAD_DS       PAD1_DS
#define MPU_CS_GPIO_SET     GPIO1_SET_STATE
#define MPU_CS_GPIO_CLR     GPIO1_CLEAR
#define MPU_CS_GPIO_OUT     GPIO1_DIR_OUT
#define MPU_CS_CLK_M        PM_CLK_GPIO1_M
#else
#define MPU_CS_PIN          (8U)      /* PORT0.8 -> D4 (свободен; P1.4 занят D10!) */
#define MPU_CS_PAD_CFG      PAD0_CFG
#define MPU_CS_PAD_PUPD     PAD0_PUPD
#define MPU_CS_PAD_DS       PAD0_DS
#define MPU_CS_GPIO_SET     GPIO0_SET_STATE
#define MPU_CS_GPIO_CLR     GPIO0_CLEAR
#define MPU_CS_GPIO_OUT     GPIO0_DIR_OUT
#define MPU_CS_CLK_M        PM_CLK_GPIO0_M
#endif

#endif /* HW_REGS_H */
