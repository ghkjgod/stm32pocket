#ifndef APP_SYSTEM_H
#define APP_SYSTEM_H

#include <stdbool.h>
#include <stdint.h>

#include "bsp_key.h"

void app_system_enter(void);
bool app_system_update(uint32_t now_ms);
bool app_system_handle_key(KeyEvent_t event);
void app_system_render(void);

#endif
