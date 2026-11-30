#ifndef BSP_LED_H
#define BSP_LED_H

#include <stdbool.h>
#include <stdint.h>

void bsp_led_init(void);
void bsp_led_update(uint32_t now_ms);
void bsp_led_notify_activity(void);
void bsp_led_set_error(bool active);

#endif
