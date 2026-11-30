#ifndef BSP_UART_H
#define BSP_UART_H

#include <stdbool.h>
#include <stdint.h>

#define UART_RX_BUF_SIZE 1024u
#define UART_TX_BUF_SIZE 512u

typedef enum {
    UART_AUTOBAUD_IDLE = 0,
    UART_AUTOBAUD_DETECTING,
    UART_AUTOBAUD_LOCKED,
    UART_AUTOBAUD_TIMEOUT,
    UART_AUTOBAUD_NO_MATCH,
} UartAutoBaudStatus_t;

typedef struct {
    uint32_t baud_rate;
    uint16_t error_permille;
    uint8_t confidence_percent;
    uint8_t inlier_count;
} UartAutoBaudResult_t;

void bsp_uart2_init(uint32_t baud_rate);
void bsp_uart2_set_baud(uint32_t baud_rate);
void bsp_uart2_stop(void);
bool bsp_uart2_read(uint8_t *value);
bool bsp_uart2_write(const uint8_t *data, uint16_t length);
bool bsp_uart2_write_text(const char *text);
void bsp_uart2_clear(void);
uint16_t bsp_uart2_pending(void);
uint16_t bsp_uart2_tx_pending(void);
uint32_t bsp_uart2_rx_count(void);
uint32_t bsp_uart2_tx_count(void);
uint32_t bsp_uart2_drop_count(void);
uint32_t bsp_uart2_tx_drop_count(void);
uint32_t bsp_uart2_error_count(void);
uint32_t bsp_uart2_baud(void);
void bsp_uart2_autobaud_start(uint32_t now_ms);
UartAutoBaudStatus_t bsp_uart2_autobaud_poll(
    uint32_t now_ms, UartAutoBaudResult_t *result);
void bsp_uart2_autobaud_cancel(void);

#endif
