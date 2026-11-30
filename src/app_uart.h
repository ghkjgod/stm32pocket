#ifndef APP_UART_H
#define APP_UART_H

#include <stdbool.h>
#include <stdint.h>

#include "bsp_key.h"

typedef enum {
    APP_UART_KEY_IGNORED = 0,
    APP_UART_KEY_HANDLED,
    APP_UART_KEY_EXIT,
} AppUartKeyResult_t;

void app_uart_enter(void);
void app_uart_leave(void);
bool app_uart_update(uint32_t now_ms);
AppUartKeyResult_t app_uart_handle_key(KeyEvent_t event);
void app_uart_render(void);

#endif
