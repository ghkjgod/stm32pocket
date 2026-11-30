#include "debug_console.h"

#include <stdint.h>

#include "bsp_key.h"
#include "debug_uart.h"
#include "log.h"

void debug_console_update(void)
{
    uint8_t value;
    KeyEvent_t event = KEY_EVENT_NONE;

    if (!debug_uart_read_byte(&value)) {
        return;
    }
    switch (value) {
    case 'w':
    case 'W':
    case '8': event = KEY_EVENT_UP; break;
    case 's':
    case 'S':
    case '2': event = KEY_EVENT_DOWN; break;
    case 'a':
    case 'A':
    case '4': event = KEY_EVENT_LEFT; break;
    case 'd':
    case 'D':
    case '6': event = KEY_EVENT_RIGHT; break;
    case 'e':
    case 'E':
    case '5': event = KEY_EVENT_OK; break;
    case 'q':
    case 'Q':
    case '0': event = KEY_EVENT_BACK; break;
    case '?':
        LOG_TAG("CONSOLE", "W/S/A/D/E/Q = UP/DOWN/LEFT/RIGHT/OK/BACK");
        break;
    default:
        break;
    }
    if (event != KEY_EVENT_NONE) {
        bsp_key_inject(event);
    }
}
