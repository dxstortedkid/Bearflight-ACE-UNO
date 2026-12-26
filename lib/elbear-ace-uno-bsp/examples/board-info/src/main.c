/* SPDX-License-Identifier: GPL-3.0-only */
/**
 * @file main.c
 * @brief Print the board profile and current clock selection over USART0.
 * @author dxstortedkid
 */
#include "elbear.h"
#include "elbear_clock.h"
#include "mik32_hal_usart.h"

static USART_HandleTypeDef console = {
    .Instance = UART_0,
    .transmitting = Enable,
    .frame = Frame_8bit,
    .stop_bit = StopBit_1,
    .mode = Asynchronous_Mode,
    .baudrate = 115200U,
};

static bool print_value(char *label, uint32_t value, char *unit)
{
    /* A uint32_t needs at most ten decimal digits plus the terminator. */
    char digits[11] = {0};
    char *start = &digits[10];
    do
    {
        *--start = (char)('0' + value % 10U);
        value /= 10U;
    } while (value);

    return HAL_USART_Print(&console, label, USART_TIMEOUT_DEFAULT) &&
           HAL_USART_Print(&console, start, USART_TIMEOUT_DEFAULT) &&
           HAL_USART_Print(&console, unit, USART_TIMEOUT_DEFAULT);
}

static bool print_detection(char *name, bool detected)
{
    return HAL_USART_Print(&console, name, USART_TIMEOUT_DEFAULT) &&
           HAL_USART_Print(&console, detected ? "detected\r\n" : "not detected\r\n",
                           USART_TIMEOUT_DEFAULT);
}

static bool print_report(void)
{
    static char *const names[] = {[ELBEAR_CLOCK_OSC32M] = "OSC32M",
                                  [ELBEAR_CLOCK_HSI32M] = "HSI32M",
                                  [ELBEAR_CLOCK_OSC32K] = "OSC32K",
                                  [ELBEAR_CLOCK_LSI32K] = "LSI32K"};
    const elbear_clock_info_t clock = elbear_clock_read();
    return HAL_USART_Print(&console,
                           "\r\n[Board Info] " ELBEAR_BOARD_NAME " rev " ELBEAR_BOARD_REVISION
                           "\r\nMCU: " ELBEAR_BOARD_MCU "\r\nBSP: " ELBEAR_BSP_VERSION "\r\n",
                           USART_TIMEOUT_DEFAULT) &&
           print_value("SRAM: ", ELBEAR_BOARD_SRAM_BYTES / 1024U, " KiB\r\n") &&
           print_value("EEPROM: ", ELBEAR_BOARD_EEPROM_BYTES / 1024U, " KiB\r\n") &&
           print_value("Flash: ", ELBEAR_BOARD_FLASH_BYTES / 1048576U, " MiB\r\n") &&
           HAL_USART_Print(&console, "Clock source: ", USART_TIMEOUT_DEFAULT) &&
           HAL_USART_Print(&console, names[clock.source], USART_TIMEOUT_DEFAULT) &&
           print_value(" (nominal ", clock.nominal_hz, " Hz)\r\n") &&
           print_detection("OSC32M: ", clock.osc32m) && print_detection("HSI32M: ", clock.hsi32m) &&
           print_detection("OSC32K: ", clock.osc32k) && print_detection("LSI32K: ", clock.lsi32k) &&
           HAL_USART_Print(&console,
                           clock.automatic_fallback ? "Auto fallback: enabled\r\n"
                                                    : "Auto fallback: disabled\r\n",
                           USART_TIMEOUT_DEFAULT) &&
           print_value("Dividers: AHB=", clock.ahb_div, " ") &&
           print_value("APB_M=", clock.apb_m_div, " ") &&
           print_value("APB_P=", clock.apb_p_div, "\r\n");
}

int main(void)
{
    __HAL_PCC_PAD_CONFIG_CLK_ENABLE();
    __HAL_PCC_GPIO_0_CLK_ENABLE();
    if (HAL_USART_Init(&console) != HAL_OK)
    {
        return 1;
    }

    for (;;)
    {
        if (!print_report())
        {
            return 2;
        }
        HAL_DelayMs(2000U);
    }
}
