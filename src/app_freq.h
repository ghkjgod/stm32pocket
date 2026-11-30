#ifndef APP_FREQ_H
#define APP_FREQ_H

#include <stdbool.h>
#include <stdint.h>

#include "bsp_key.h"

void app_freq_enter(void);
void app_freq_leave(void);
bool app_freq_update(uint32_t now_ms);
bool app_freq_handle_key(KeyEvent_t event);
void app_freq_render(void);

#endif
