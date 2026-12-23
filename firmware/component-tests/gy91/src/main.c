/* SPDX-License-Identifier: GPL-3.0-only */
/** @file main.c
 * @brief Standalone GY-91 bench console for Elbear ACE UNO.
 * @author dxstortedkid
 */
#include "config.h"
#include "gy91.h"
#include "mik32_hal_pcc.h"
#include "mik32_hal_usart.h"
#include "spi.h"
#if GY91_BENCH_PROFILE
#include "accel_profile.h"
#endif

static USART_HandleTypeDef uart = {.Instance = UART_0,
                                   .transmitting = Enable,
                                   .receiving = Enable,
                                   .frame = Frame_8bit,
                                   .stop_bit = StopBit_1,
                                   .mode = Asynchronous_Mode,
                                   .baudrate = CONSOLE_BAUD};

static void text(char *s)
{
    HAL_USART_Print(&uart, s, USART_TIMEOUT_DEFAULT);
}

static void number(int32_t value)
{
    char buf[12] = {0};
    char *p = buf + 11;
    uint32_t n = value < 0 ? 0U - (uint32_t)value : (uint32_t)value;
    do
    {
        *--p = '0' + n % 10;
        n /= 10;
    } while (n);
    if (value < 0)
    {
        *--p = '-';
    }
    text(p);
}

static void select_device(device_t dev, GPIO_PinState level)
{
    if (dev == MPU)
    {
        HAL_GPIO_WritePin(MPU_CS_PORT, MPU_CS_PIN, level);
    }
    else
    {
        HAL_GPIO_WritePin(BMP_CS_PORT, BMP_CS_PIN, level);
    }
}

static void spi_reset(void)
{
    SPI_1->ENABLE = 0;
    SPI_1->ENABLE = SPI_ENABLE_CLEAR_RX_FIFO_M | SPI_ENABLE_CLEAR_TX_FIFO_M;
    SPI_1->TX_THR = 1;
    SPI_1->CONFIG = SPI_CONFIG_MASTER_M | SPI_CONFIG_CLK_PH_M | SPI_CONFIG_CLK_POL_M |
                    SPI_CONFIG_BAUD_RATE_DIV_32_M | SPI_CONFIG_MANUAL_CS_M | SPI_CONFIG_CS_0_M;
    SPI_1->ENABLE = SPI_ENABLE_M;
}

static bool transfer(device_t dev, uint8_t reg, const uint8_t *out, uint8_t *in, unsigned len)
{
    select_device(dev, GPIO_PIN_LOW);
    uint8_t tx = out ? reg & 0x7f : reg | 0x80;
    for (unsigned i = 0; i <= len; ++i)
    {
        SPI_1->TXDATA = tx;
        unsigned guard = 4096;
        while (!(SPI_1->INT_STATUS & SPI_INT_STATUS_RX_FIFO_NOT_EMPTY_M))
        {
            if (--guard == 0)
            {
                select_device(dev, GPIO_PIN_HIGH);
                spi_reset();
                return false;
            }
        }
        uint8_t rx = SPI_1->RXDATA;
        if (in && i)
        {
            in[i - 1] = rx;
        }
        tx = out && i < len ? out[i] : 0;
    }
    select_device(dev, GPIO_PIN_HIGH);
    return true;
}

static bool bus_init(void)
{
    __HAL_PCC_SPI_1_CLK_ENABLE();
    GPIO_InitTypeDef cs = {.Mode = HAL_GPIO_MODE_GPIO_OUTPUT, .Pull = HAL_GPIO_PULL_UP};
    cs.Pin = MPU_CS_PIN;
    if (HAL_GPIO_Init(MPU_CS_PORT, &cs) != HAL_OK)
    {
        return false;
    }
    select_device(MPU, GPIO_PIN_HIGH);
    cs.Pin = BMP_CS_PIN;
    if (HAL_GPIO_Init(BMP_CS_PORT, &cs) != HAL_OK)
    {
        return false;
    }
    select_device(BARO, GPIO_PIN_HIGH);
    GPIO_InitTypeDef bus = {.Pin = ELBEAR_D11_PIN | ELBEAR_D12_PIN | ELBEAR_D13_PIN | GPIO_PIN_3,
                            .Mode = HAL_GPIO_MODE_SERIAL,
                            .Pull = HAL_GPIO_PULL_UP};
    if (HAL_GPIO_Init(GPIO_1, &bus) != HAL_OK)
    {
        return false;
    }
    spi_reset();
    HAL_DelayMs(100);
    return true;
}

static void status(gy91_t *m)
{
    static const char hex[] = "0123456789ABCDEF";
    for (int i = 0; i < 2; ++i)
    {
        text(i == MPU ? "MPU WHO_AM_I=0x" : "BARO ID=0x");
        char id[] = {hex[m->id[i] >> 4], hex[m->id[i] & 15], 0};
        text(id);
        text(m->ready[i] ? " OK\r\n" : " NOT READY\r\n");
    }
}

static void vector(char *label, int16_t *v, int16_t *offset)
{
    text(label);
    for (int i = 0; i < 3; ++i)
    {
        text(" ");
        number(v[i] - (offset ? offset[i] : 0));
    }
    text("\r\n");
}

static void decimal(int32_t value, int32_t scale)
{
    if (value < 0)
    {
        text("-");
        value = -value;
    }
    number(value / scale);
    text(".");
    while (scale > 1)
    {
        scale /= 10;
        number(value / scale % 10);
    }
}

static void physical_vector(char *label, int16_t *v, const int16_t *bias)
{
    text(label);
    for (int i = 0; i < 3; ++i)
    {
        /* +/-8 g: 4096 counts/g. +/-2000 deg/s: 16.4 counts/(deg/s). */
        int32_t numerator = bias ? (v[i] - bias[i]) * 10000 : v[i] * 1000;
        int32_t divisor = bias ? 164 : 4096;
        int32_t half = numerator < 0 ? -divisor / 2 : divisor / 2;
        text(" ");
        decimal((numerator + half) / divisor, 1000);
    }
    text("\r\n");
}

static void sample(gy91_t *m)
{
    sample_t s;
    if (gy91_sample(m, &s))
    {
        vector("ACC raw:", s.accel, 0);
        vector("GYR raw:", s.gyro, 0);
        vector("GYR corrected:", s.gyro, m->bias);
        physical_vector("ACC (g):", s.accel, 0);
#if GY91_BENCH_PROFILE
        text("ACC calibrated (g):");
        for (unsigned i = 0; i < 3; ++i)
        {
            text(" ");
            decimal(accel_mg(s.accel[i], i), 1000);
        }
        text("\r\n");
#endif
        physical_vector("GYR (deg/s):", s.gyro, m->bias);
    }
    else
    {
        text("MPU unavailable\r\n");
    }
    uint32_t pressure, temperature;
    if (gy91_baro(m, &pressure, &temperature))
    {
        text("BARO raw P=");
        number(pressure);
        text(" T=");
        number(temperature);
        text("\r\n");
        int32_t pa, centi_c;
        if (gy91_compensate(m, pressure, temperature, &pa, &centi_c))
        {
            text("BARO: ");
            decimal(centi_c, 100);
            text(" °C | ");
            number(pa);
            text(" Pa\r\n");
        }
        else
        {
            text("BARO compensation unavailable; retry probe (p)\r\n");
        }
    }
    else
    {
        text("BARO unavailable\r\n");
    }
}

int main(void)
{
    __HAL_PCC_PAD_CONFIG_CLK_ENABLE();
    __HAL_PCC_GPIO_0_CLK_ENABLE();
    __HAL_PCC_GPIO_1_CLK_ENABLE();
    if (HAL_USART_Init(&uart) != HAL_OK || !bus_init())
    {
        return 1;
    }
    gy91_t module = {.transfer = transfer};
    gy91_probe(&module);
    bool stream = false;
    for (;;)
    {
        if (HAL_USART_RXNE_ReadFlag(&uart))
        {
            switch (HAL_USART_ReadByte(&uart))
            {
            case 'i':
                status(&module);
                break;
            case 'p':
                gy91_probe(&module);
                status(&module);
                break;
            case 'r':
                sample(&module);
                break;
            case 's':
                stream = !stream;
                text(stream ? "Stream ON\r\n" : "Stream OFF\r\n");
                break;
            case 'c':
                if (module.ready[MPU] && gy91_calibrate(&module, HAL_DelayMs))
                {
                    vector("Gyro bias:", module.bias, 0);
                }
                else
                {
                    text("Calibration failed: check MPU and keep still\r\n");
                }
                break;
            case '?':
                text("GY-91: i status | p probe/reset | r read | s stream | c gyro zero\r\n");
                break;
            }
        }
        if (stream)
        {
            sample(&module);
            HAL_DelayMs(250);
        }
    }
}
