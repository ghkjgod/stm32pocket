#ifndef APP_VOLTMETER_H
#define APP_VOLTMETER_H

#include <stdbool.h>
#include <stdint.h>

#include "bsp_key.h"

void app_voltmeter_enter(void);
void app_voltmeter_leave(void);
bool app_voltmeter_update(uint32_t now_ms);
bool app_voltmeter_handle_key(KeyEvent_t event);
void app_voltmeter_render(void);

#endif
