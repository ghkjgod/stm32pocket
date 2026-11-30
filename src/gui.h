#ifndef GUI_H
#define GUI_H

#include <stdbool.h>
#include <stdint.h>

void GUI_Init(void);
void GUI_Clear(void);
void GUI_Flush(void);
void GUI_DrawPixel(uint8_t x, uint8_t y, bool on);
void GUI_DrawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, bool on);
void GUI_DrawRect(uint8_t x, uint8_t y, uint8_t width, uint8_t height, bool on);
void GUI_FillRect(uint8_t x, uint8_t y, uint8_t width, uint8_t height, bool on);
void GUI_DrawString(uint8_t x, uint8_t y, const char *text);
void GUI_DrawNumber(uint8_t x, uint8_t y, int32_t value);
void GUI_DrawMenu(const char *const *items, uint8_t item_count,
                  uint8_t selected, uint8_t first_visible,
                  uint8_t visible_count, uint8_t y);
void GUI_DrawProgressBar(uint8_t x, uint8_t y, uint8_t width, uint8_t height,
                         uint8_t percent);

#endif
