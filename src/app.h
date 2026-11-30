#ifndef APP_H
#define APP_H

#include <stdint.h>

typedef enum {
    PAGE_HOME = 0,
    PAGE_UART,
    PAGE_VOLTMETER,
    PAGE_SCOPE,
    PAGE_FREQ,
    PAGE_PWM,
    PAGE_TETRIS,
    PAGE_SYSTEM,
    PAGE_COUNT,
} PageId_t;

void app_init(void);
void app_update(uint32_t now_ms);
void app_render(uint32_t now_ms);
PageId_t app_current_page(void);
void app_request_render(void);

#endif
