/* SPDX-License-Identifier: GPL-3.0-only */
/**
 * @file main.c
 * @brief Print the board profile and current clock selection over USART0.
 * @author dxstortedkid
 */
#include "elbear.h"
#include "mik32_hal_pcc.h"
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

static bool print_report(void)
{
    return HAL_USART_Print(&console,
                           "\r\n[Board Info] " ELBEAR_BOARD_NAME " rev " ELBEAR_BOARD_REVISION
                           "\r\nMCU: " ELBEAR_BOARD_MCU "\r\nBSP: " ELBEAR_BSP_VERSION "\r\n",
                           USART_TIMEOUT_DEFAULT) &&
           print_value("SRAM: ", ELBEAR_BOARD_SRAM_BYTES / 1024U, " KiB\r\n") &&
           print_value("EEPROM: ", ELBEAR_BOARD_EEPROM_BYTES / 1024U, " KiB\r\n") &&
           print_value("Flash: ", ELBEAR_BOARD_FLASH_BYTES / 1048576U, " MiB\r\n") &&
           print_value("System clock (HAL): ", HAL_PCC_GetSysClockFreq(), " Hz\r\n");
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
