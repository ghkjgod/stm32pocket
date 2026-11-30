#include "app_voltmeter.h"

#include "bsp_adc.h"
#include "gui.h"
#include "log.h"

static void draw_millivolts(uint8_t x, uint8_t y, uint16_t millivolts)
{
    char fraction[4];
    const uint16_t remainder = (uint16_t)(millivolts % 1000u);

    GUI_DrawNumber(x, y, millivolts / 1000u);
    GUI_DrawString((uint8_t)(x + 6u), y, ".");
    fraction[0] = (char)('0' + (remainder / 100u));
    fraction[1] = (char)('0' + ((remainder / 10u) % 10u));
    fraction[2] = (char)('0' + (remainder % 10u));
    fraction[3] = '\0';
    GUI_DrawString((uint8_t)(x + 12u), y, fraction);
}

void app_voltmeter_enter(void)
{
    bsp_adc_voltmeter_start();
    LOG_INFO("Voltmeter started");
}

void app_voltmeter_leave(void) { bsp_adc_stop(); }
bool app_voltmeter_update(uint32_t now_ms)
{
    return bsp_adc_voltmeter_update(now_ms);
}

bool app_voltmeter_handle_key(KeyEvent_t event)
{
    if (event == KEY_EVENT_OK) {
        bsp_adc_voltmeter_reset_range();
        return false;
    }
    return event == KEY_EVENT_BACK;
}

void app_voltmeter_render(void)
{
    const uint16_t raw = bsp_adc_raw();

    GUI_DrawString(34u, 0u, "VOLTMETER");
    GUI_DrawLine(0, 9, 127, 9, true);
    draw_millivolts(38u, 15u, bsp_adc_raw_to_mv(raw));
    GUI_DrawString(68u, 15u, "V");
    GUI_DrawString(0u, 29u, "RAW:");
    GUI_DrawNumber(30u, 29u, raw);
    GUI_DrawString(0u, 41u, "MIN:");
    draw_millivolts(30u, 41u, bsp_adc_raw_to_mv(bsp_adc_min_raw()));
    GUI_DrawString(0u, 53u, "MAX:");
    draw_millivolts(30u, 53u, bsp_adc_raw_to_mv(bsp_adc_max_raw()));
}
