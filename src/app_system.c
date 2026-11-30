#include "app_system.h"

#include "bsp_uart.h"
#include "gui.h"
#include "system_clock.h"

static uint32_t g_uptime_seconds;
static uint32_t g_next_update_ms;

void app_system_enter(void)
{
    g_next_update_ms = 0u;
}

bool app_system_update(uint32_t now_ms)
{
    if ((int32_t)(now_ms - g_next_update_ms) < 0) {
        return false;
    }
    g_uptime_seconds = now_ms / 1000u;
    g_next_update_ms = now_ms + 1000u;
    return true;
}

bool app_system_handle_key(KeyEvent_t event)
{
    return event == KEY_EVENT_BACK;
}

void app_system_render(void)
{
    const uint32_t uart2_baud = bsp_uart2_baud();

    GUI_DrawString(31u, 0u, "SYSTEM INFO");
    GUI_DrawLine(0, 9, 127, 9, true);
    GUI_DrawString(0u, 13u, "STM32F103C8T6");
    GUI_DrawNumber(84u, 13u,
                   (int32_t)(system_core_clock_hz() / 1000000u));
    GUI_DrawString(99u, 13u, "MHZ");
    GUI_DrawString(0u, 23u, "UART1 115200 8N1");
    GUI_DrawString(0u, 33u, "UART2");
    GUI_DrawNumber(36u, 33u,
                   (int32_t)((uart2_baud != 0u) ? uart2_baud : 115200u));
    GUI_DrawString(0u, 43u, "VERSION 0.3.0");
    GUI_DrawString(0u, 53u, "UPTIME:");
    GUI_DrawNumber(42u, 53u, (int32_t)g_uptime_seconds);
    GUI_DrawString(96u, 53u, "S");
}
