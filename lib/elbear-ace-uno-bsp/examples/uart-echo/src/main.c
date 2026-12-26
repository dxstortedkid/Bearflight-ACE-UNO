/* SPDX-License-Identifier: GPL-3.0-only */
/**
 * @file main.c
 * @brief Echo raw bytes on Elbear ACE UNO USART0 without line editing.
 * @author dxstortedkid
 */
#include "mik32_hal_pcc.h"
#include "mik32_hal_usart.h"

int main(void)
{
    USART_HandleTypeDef console = {
        .Instance = UART_0,
        .transmitting = Enable,
        .receiving = Enable,
        .frame = Frame_8bit,
        .stop_bit = StopBit_1,
        .mode = Asynchronous_Mode,
        .baudrate = 115200U,
    };

    __HAL_PCC_PAD_CONFIG_CLK_ENABLE();
    __HAL_PCC_GPIO_0_CLK_ENABLE();
    if (HAL_USART_Init(&console) != HAL_OK)
    {
        return 1;
    }

    for (;;)
    {
        /* Wait for room in the transmit register, not for the entire frame to finish. */
        if (HAL_USART_RXNE_ReadFlag(&console) && HAL_USART_TXE_ReadFlag(&console))
        {
            HAL_USART_WriteByte(&console, HAL_USART_ReadByte(&console));
        }
    }
}
