/**
 * @file uart.h
 * @brief Неблокирующий драйвер USART_0 с кольцевым буфером передачи (512 Б).
 */
#ifndef UART_H
#define UART_H

#include <stdbool.h>
#include "q16.h"

void          uart_init(uint32_t baud_div);
RAM_FUNC void uart_pump(void);
void          uart_flush(void);
RAM_FUNC bool uart_getc(char *ch);

void          uart_putc(char c);
void          uart_puts(const char *s);
void          uart_put_int(int32_t v);
void          uart_put_hex8(uint8_t v);
void          uart_put_q16(q16_t v);

#endif /* UART_H */
