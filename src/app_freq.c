#include "app_freq.h"

#include "bsp_freq.h"
#include "gui.h"
#include "log.h"

static uint32_t g_next_update_ms;

static void draw_three_digits(uint8_t x, uint8_t y, uint16_t value)
{
    char text[4];

    text[0] = (char)('0' + ((value / 100u) % 10u));
    text[1] = (char)('0' + ((value / 10u) % 10u));
    text[2] = (char)('0' + (value % 10u));
    text[3] = '\0';
    GUI_DrawString(x, y, text);
}

void app_freq_enter(void)
{
    bsp_freq_start();
    g_next_update_ms = 0u;
    LOG_INFO("Frequency input capture started");
}

void app_freq_leave(void) { bsp_freq_stop(); }

bool app_freq_update(uint32_t now_ms)
{
    if ((int32_t)(now_ms - g_next_update_ms) < 0) {
        return false;
    }
    g_next_update_ms = now_ms + 100u;
    bsp_freq_update(now_ms);
    return true;
}

bool app_freq_handle_key(KeyEvent_t event) { return event == KEY_EVENT_BACK; }

void app_freq_render(void)
{
    const FreqStatus_t status = bsp_freq_status();
    const uint32_t frequency_millihz = bsp_freq_millihz();
    const uint32_t period_us = bsp_freq_period_us();
    const uint16_t duty = bsp_freq_duty_permille();

    GUI_DrawString(34u, 0u, "FREQUENCY");
    GUI_DrawLine(0, 9, 127, 9, true);
    if (status != FREQ_STATUS_VALID) {
        const char *message = "NO SIGNAL";

        if (status == FREQ_STATUS_TOO_LOW) {
            message = "FREQ TOO LOW";
        } else if (status == FREQ_STATUS_TOO_HIGH) {
            message = "FREQ TOO HIGH";
        }
        GUI_DrawString(30u, 24u, message);
        return;
    }

    if (frequency_millihz >= 1000000u) {
        GUI_DrawNumber(20u, 14u, (int32_t)(frequency_millihz / 1000000u));
        GUI_DrawString(32u, 14u, ".");
        draw_three_digits(38u, 14u,
            (uint16_t)((frequency_millihz / 1000u) % 1000u));
        GUI_DrawString(62u, 14u, "KHZ");
    } else {
        GUI_DrawNumber(20u, 14u, (int32_t)(frequency_millihz / 1000u));
        GUI_DrawString(62u, 14u, "HZ");
    }
    GUI_DrawString(0u, 31u, "PERIOD:");
    GUI_DrawNumber(48u, 31u, (int32_t)period_us);
    GUI_DrawString(90u, 31u, "US");
    GUI_DrawString(0u, 45u, "DUTY:");
    GUI_DrawNumber(36u, 45u, duty / 10u);
    GUI_DrawString(54u, 45u, ".");
    GUI_DrawNumber(60u, 45u, duty % 10u);
    GUI_DrawString(68u, 45u, "%");
}
