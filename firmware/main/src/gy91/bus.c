/* SPDX-License-Identifier: GPL-3.0-only */
#include "bus.h"
#include "hal/board_pins.h"
#include "tune_cfg.h"
#define SPI_EN_M         (1UL << 0)
#define SPI_CLR_TX_M     (1UL << 2)
#define SPI_CLR_RX_M     (1UL << 3)
#define SPI_CFG_BASE     ((1UL << 14) | (0x0EUL << 10) | (1UL << 2) | (1UL << 1) | (1UL << 0))
#define SPI_DIV_1MHZ     (0x04UL)
#define SPI_DIV_8MHZ     (0x01UL)
#define SPI_ST_ERR_M     ((1UL << 0) | (1UL << 1))
#define SPI_ST_TX_FULL_M (1UL << 3)
#define SPI_ST_RX_NE_M   (1UL << 4)
#define SPI_ST_ACTIVE_M  (1UL << 15)
#define SPI_FIFO_DEPTH   (8U)

FORCE_INLINE void cs_select(uint32_t dev)
{
    if (dev == DEV_MPU)
        MPU_CS_GPIO_CLR = (1UL << MPU_CS_PIN);
    else
        GPIO1_CLEAR = (1UL << PIN_BMP_CSB);
}

FORCE_INLINE void cs_release(uint32_t dev)
{
    if (dev == DEV_MPU)
        MPU_CS_GPIO_SET = (1UL << MPU_CS_PIN);
    else
        GPIO1_SET_STATE = (1UL << PIN_BMP_CSB);
}

static void spi1_set_div(uint32_t div)
{
    SPI1->ENABLE = 0UL;
    SPI1->ENABLE = SPI_CLR_RX_M | SPI_CLR_TX_M;
    SPI1->TX_THR = 1UL;
    SPI1->DELAY = 0UL;
    SPI1->CONFIG = SPI_CFG_BASE | ((div & 0x07UL) << 3U);
    SPI1->ENABLE = SPI_EN_M;
}

RAM_FUNC bool gy91_transfer(uint32_t dev, const uint8_t *tx, uint8_t *rx, uint32_t len)
{
    if (SPI1->STATUS & SPI_ST_ERR_M)
    {
        SPI1->ENABLE = 0UL;
        SPI1->ENABLE = SPI_CLR_RX_M | SPI_CLR_TX_M;
        SPI1->ENABLE = SPI_EN_M;
    }

    cs_select(dev);

    uint32_t tx_i = 0U, rx_i = 0U;
    uint32_t guard = len * 256U;
    while ((rx_i < len) && (--guard > 0U))
    {
        uint32_t st = SPI1->STATUS;
        if ((tx_i < len) && ((tx_i - rx_i) < SPI_FIFO_DEPTH) && !(st & SPI_ST_TX_FULL_M))
        {
            SPI1->TXDATA = tx ? tx[tx_i] : 0x00U;
            tx_i++;
        }
        if (st & SPI_ST_RX_NE_M)
        {
            uint8_t b = (uint8_t)SPI1->RXDATA;
            if (rx)
                rx[rx_i] = b;
            rx_i++;
        }
    }

    guard = 128U;
    while ((SPI1->STATUS & SPI_ST_ACTIVE_M) && (--guard > 0U))
    {
    }
    cs_release(dev);

    return (rx_i == len);
}

void gy91_bus_init(void)
{
    PM_CLK_APB_P_SET = PM_CLK_SPI1_M | PM_CLK_GPIO1_M | MPU_CS_CLK_M;

    PAD1_CFG = (PAD1_CFG & ~0xFFUL) | 0x55UL;
    uint32_t p1_pupd_m = (0x03UL << 0U) | (0x03UL << 6U);
    PAD1_PUPD = (PAD1_PUPD & ~p1_pupd_m) | ((0x01UL << 0U) | (0x01UL << 6U));
    uint32_t p1_ds_m = (0x03UL << 2U) | (0x03UL << 4U);
    PAD1_DS = (PAD1_DS & ~p1_ds_m) | ((0x02UL << 2U) | (0x02UL << 4U));

    uint32_t mpu_sh = 2U * MPU_CS_PIN;
    MPU_CS_PAD_CFG &= ~(0x03UL << mpu_sh);
    MPU_CS_PAD_PUPD = (MPU_CS_PAD_PUPD & ~(0x03UL << mpu_sh)) | (0x01UL << mpu_sh);
    MPU_CS_PAD_DS = (MPU_CS_PAD_DS & ~(0x03UL << mpu_sh)) | (0x02UL << mpu_sh);
    MPU_CS_GPIO_SET = (1UL << MPU_CS_PIN);
    MPU_CS_GPIO_OUT = (1UL << MPU_CS_PIN);

#if BARO_ENABLED
    uint32_t bmp_sh = 2U * PIN_BMP_CSB;
    PAD1_CFG &= ~(0x03UL << bmp_sh);
    PAD1_PUPD = (PAD1_PUPD & ~(0x03UL << bmp_sh)) | (0x01UL << bmp_sh);
    PAD1_DS = (PAD1_DS & ~(0x03UL << bmp_sh)) | (0x02UL << bmp_sh);
    GPIO1_SET_STATE = (1UL << PIN_BMP_CSB);
    GPIO1_DIR_OUT = (1UL << PIN_BMP_CSB);
#endif

    spi1_set_div(SPI_DIV_1MHZ);
}

void gy91_bus_fast(void)
{
    spi1_set_div(SPI_DIV_8MHZ);
}
