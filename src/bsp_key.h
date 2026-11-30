#ifndef BSP_KEY_H
#define BSP_KEY_H

#include <stdint.h>

typedef enum {
    KEY_EVENT_NONE = 0,
    KEY_EVENT_UP,
    KEY_EVENT_DOWN,
    KEY_EVENT_LEFT,
    KEY_EVENT_RIGHT,
    KEY_EVENT_OK,
    KEY_EVENT_BACK,
} KeyEvent_t;

void bsp_key_init(void);
void bsp_key_update(uint32_t now_ms);
KeyEvent_t Key_GetEvent(void);
void bsp_key_inject(KeyEvent_t event);
const char *bsp_key_event_name(KeyEvent_t event);

#endif
