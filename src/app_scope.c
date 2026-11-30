#include "app_scope.h"

#include "bsp_adc.h"
#include "gui.h"
#include "log.h"

void app_scope_enter(void)
{
    bsp_scope_start();
    LOG_INFO("Scope 10 kS/s started");
}

void app_scope_leave(void) { bsp_scope_stop(); }
bool app_scope_update(uint32_t now_ms) { return bsp_scope_update(now_ms); }
bool app_scope_handle_key(KeyEvent_t event) { return event == KEY_EVENT_BACK; }

void app_scope_render(void)
{
    const uint16_t *const samples = bsp_scope_display_buffer();
    const uint16_t minimum = bsp_scope_min_raw();
    const uint16_t maximum = bsp_scope_max_raw();
    const uint16_t range = (maximum > minimum) ?
                           (uint16_t)(maximum - minimum) : 1u;
    uint8_t x;
    int16_t previous_y = 28;

    GUI_DrawString(0u, 0u, "CH1 AUTO 10KS/S");
    GUI_DrawLine(0, 9, 127, 9, true);
    GUI_DrawLine(0, 28, 127, 28, true);
    for (x = 0u; x < SCOPE_DISPLAY_POINTS; ++x) {
        const int16_t y = (int16_t)(43u -
            (((uint32_t)(samples[x] - minimum) * 30u) / range));

        if (x > 0u) {
            GUI_DrawLine((int16_t)(x - 1u), previous_y, x, y, true);
        }
        previous_y = y;
    }
    GUI_DrawString(0u, 47u, "MN:");
    GUI_DrawNumber(18u, 47u, minimum);
    GUI_DrawString(66u, 47u, "MX:");
    GUI_DrawNumber(84u, 47u, maximum);
    GUI_DrawString(0u, 56u, "AV:");
    GUI_DrawNumber(18u, 56u, bsp_scope_average_raw());
    GUI_DrawString(72u, 56u, "1.3MS/D");
}
