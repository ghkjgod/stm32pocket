#ifndef APP_SCOPE_H
#define APP_SCOPE_H

#include <stdbool.h>
#include <stdint.h>

#include "bsp_key.h"

void app_scope_enter(void);
void app_scope_leave(void);
bool app_scope_update(uint32_t now_ms);
bool app_scope_handle_key(KeyEvent_t event);
void app_scope_render(void);

#endif
