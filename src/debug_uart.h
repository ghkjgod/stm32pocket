#ifndef DEBUG_UART_H
#define DEBUG_UART_H

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

void debug_uart_init(void);
void debug_uart_write(const char *text);
void debug_uart_write_bytes(const uint8_t *data, size_t length);
bool debug_uart_read_byte(uint8_t *value);

#endif
