#include "gui.h"

#include <stddef.h>

#include "u8g2_port.h"

static u8g2_t *g_u8g2;

static void select_color(bool on)
{
    u8g2_SetDrawColor(g_u8g2, on ? 1u : 0u);
}

void GUI_Init(void)
{
    u8g2_port_init();
    g_u8g2 = u8g2_port_context();
    u8g2_SetFont(g_u8g2, u8g2_font_5x8_tf);
    u8g2_SetFontPosTop(g_u8g2);
    u8g2_SetFontMode(g_u8g2, 0u);
    select_color(true);
}

void GUI_Clear(void)
{
    u8g2_ClearBuffer(g_u8g2);
}

void GUI_Flush(void)
{
    u8g2_SendBuffer(g_u8g2);
}

void GUI_DrawPixel(uint8_t x, uint8_t y, bool on)
{
    select_color(on);
    u8g2_DrawPixel(g_u8g2, x, y);
}

void GUI_DrawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, bool on)
{
    select_color(on);
    u8g2_DrawLine(g_u8g2, x0, y0, x1, y1);
}

void GUI_DrawRect(uint8_t x, uint8_t y, uint8_t width, uint8_t height, bool on)
{
    select_color(on);
    u8g2_DrawFrame(g_u8g2, x, y, width, height);
}

void GUI_FillRect(uint8_t x, uint8_t y, uint8_t width, uint8_t height, bool on)
{
    select_color(on);
    u8g2_DrawBox(g_u8g2, x, y, width, height);
}

void GUI_DrawString(uint8_t x, uint8_t y, const char *text)
{
    select_color(true);
    (void)u8g2_DrawStr(g_u8g2, x, y, text);
}

void GUI_DrawNumber(uint8_t x, uint8_t y, int32_t value)
{
    static const uint32_t places[] = {
        1000000000u, 100000000u, 10000000u, 1000000u, 100000u,
        10000u, 1000u, 100u, 10u, 1u,
    };
    char text[12];
    uint32_t magnitude = (uint32_t)value;
    bool started = false;
    size_t output = 0u;
    size_t index;

    if (value < 0) {
        text[output++] = '-';
        magnitude = 0u - magnitude;
    }
    for (index = 0u; index < (sizeof(places) / sizeof(places[0])); ++index) {
        uint8_t digit = 0u;

        while (magnitude >= places[index]) {
            magnitude -= places[index];
            ++digit;
        }
        if ((digit != 0u) || started || (places[index] == 1u)) {
            text[output++] = (char)('0' + digit);
            started = true;
        }
    }
    text[output] = '\0';
    GUI_DrawString(x, y, text);
}

void GUI_DrawMenu(const char *const *items, uint8_t item_count,
                  uint8_t selected, uint8_t first_visible,
                  uint8_t visible_count, uint8_t y)
{
    uint8_t row;

    for (row = 0u; row < visible_count; ++row) {
        const uint8_t item = (uint8_t)(first_visible + row);
        const uint8_t row_y = (uint8_t)(y + (row * 9u));

        if (item >= item_count) {
            break;
        }
        GUI_DrawString(0u, row_y, (item == selected) ? ">" : " ");
        GUI_DrawString(7u, row_y, items[item]);
    }
}

void GUI_DrawProgressBar(uint8_t x, uint8_t y, uint8_t width, uint8_t height,
                         uint8_t percent)
{
    uint8_t fill_width;

    if ((width < 3u) || (height < 3u)) {
        return;
    }
    if (percent > 100u) {
        percent = 100u;
    }
    GUI_DrawRect(x, y, width, height, true);
    fill_width = (uint8_t)(((uint16_t)(width - 2u) * percent) / 100u);
    GUI_FillRect((uint8_t)(x + 1u), (uint8_t)(y + 1u), fill_width,
                 (uint8_t)(height - 2u), true);
}
