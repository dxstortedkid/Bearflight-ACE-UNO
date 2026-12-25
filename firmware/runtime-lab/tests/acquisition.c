/* SPDX-License-Identifier: GPL-3.0-only */
#include "mik32_spi.h"
#include "mpu6500.h"
#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

static SPI_TypeDef spi;
static uint32_t tick;
static unsigned sent, received, depth;

static uint32_t clock_only(void)
{
    return tick++;
}

/* Model the next status snapshot after each poll. Delay RX until the sender
 * has exhausted all eight credits, then drain the remaining bytes. */
static uint32_t clock_bus(void)
{
    /* The driver has sampled status but will read RXDATA after this clock read. */
    if (spi.INT_STATUS & SPI_INT_STATUS_RX_FIFO_NOT_EMPTY_M)
        spi.RXDATA = 255 - received++;
    if (spi.TXDATA != 256)
    {
        assert(spi.TXDATA == sent);
        ++sent;
        spi.TXDATA = 256;
    }
    if (sent - received > depth)
        depth = sent - received;
    assert(depth <= 8);
    spi.INT_STATUS = 0;
    if (received < sent && (tick > 16 || sent == 16))
        spi.INT_STATUS = SPI_INT_STATUS_RX_FIFO_NOT_EMPTY_M;
    return tick++;
}

static void bus_test(void)
{
    uint8_t bytes[16];
    for (unsigned i = 0; i < sizeof bytes; ++i)
        bytes[i] = (uint8_t)i;
    mik32_spi_start(&spi, SPI_CONFIG_BAUD_RATE_DIV_32_M);
    assert(spi.CONFIG == 0x7c21 && spi.ENABLE == 1 && spi.TX_THR == 1);
    spi.INT_STATUS = 0;
    spi.TXDATA = 256;
    assert(mik32_spi_exchange(&spi, bytes, 16, clock_bus, 100) == 0);
    assert(sent == 16 && received == 16 && depth == 8);
    for (unsigned i = 0; i < sizeof bytes; ++i)
        assert(bytes[i] == 255 - i);
    spi.INT_STATUS = SPI_INT_STATUS_RX_FIFO_NOT_EMPTY_M;
    assert(mik32_spi_exchange(&spi, bytes, 2, clock_only, 10) == SPI_LAB_EXCESS);
    spi.INT_STATUS = SPI_INT_STATUS_MODE_FAIL_M | SPI_INT_STATUS_RX_OVERFLOW_M;
    assert(mik32_spi_exchange(&spi, bytes, 2, clock_only, 10) == 3);
    tick = UINT32_MAX - 4;
    spi.INT_STATUS = SPI_INT_STATUS_TX_FIFO_FULL_M;
    assert(mik32_spi_exchange(&spi, bytes, 2, clock_only, 10) == SPI_LAB_TIMEOUT);
    assert(tick == 6);
    spi.INT_STATUS = SPI_INT_STATUS_SPI_ACTIVE_M;
    assert(mik32_spi_exchange(&spi, bytes, 0, clock_only, 10) == SPI_LAB_TIMEOUT);
}

static uint8_t regs[128];
static unsigned writes;
static uint32_t failure;
static bool corrupt;

static uint32_t exchange(uint8_t *frame, unsigned count)
{
    if (failure)
        return failure;
    unsigned reg = frame[0] & 127U;
    if (frame[0] & 128U)
    {
        assert(reg + count - 1 <= sizeof regs);
        memcpy(frame + 1, regs + reg, count - 1);
        if (reg == 0x19 && corrupt)
            frame[1] ^= 1;
    }
    else
    {
        assert(count == 2);
        regs[reg] = frame[1];
        ++writes;
    }
    return 0;
}

static void wait_us(uint32_t us)
{
    assert(us == 1000 || us == 50000);
}

int main(void)
{
    bus_test();
    uint8_t id = 0;
    assert(mpu_configure(exchange, wait_us, 0, &id) == MPU_ID_ERROR && writes == 0);
    regs[0x75] = 0x70;
    corrupt = true;
    assert(mpu_configure(exchange, wait_us, 1, &id) == (MPU_CONFIG_ERROR | 0x19));
    corrupt = false;
    assert(!mpu_configure(exchange, wait_us, 1, &id));
    assert(id == 112 && regs[0x19] == 1 && regs[0x1a] == 2 && regs[0x37] == 0);
    const uint8_t burst[] = {1, 0x80, 0, 0x7f, 0xff, 0xff, 0xff, 1, 2, 0, 0, 0, 1, 0xfe, 0xdc};
    memcpy(regs + 0x3a, burst, sizeof burst);
    MpuSample sample = {0};
    assert(!mpu_sample(exchange, &sample) && sample.status == 1);
    assert(sample.accel[0] == -32768 && sample.accel[1] == 32767 && sample.accel[2] == -1);
    assert(sample.gyro[0] == 0 && sample.gyro[1] == 1 && sample.gyro[2] == -292);
    for (unsigned status = 2; status <= 255; ++status)
    {
        regs[0x3a] = (uint8_t)status;
        regs[0x3b] = 0xff;
        assert(mpu_sample(exchange, &sample) == (MPU_STATUS_ERROR | status));
        assert(sample.status == 0 && sample.accel[0] == -32768);
    }
    regs[0x3a] = regs[0x3b] = 0;
    assert(!mpu_sample(exchange, &sample) && !sample.status && sample.accel[0] == -32768);
    failure = SPI_LAB_TIMEOUT;
    sample.status = 1;
    assert(mpu_sample(exchange, &sample) == failure && !sample.status && sample.accel[0] == -32768);
    puts("PASS: FIFO bounds, timeout wrap, faults, identity, readback, freshness and signed axes");
}
