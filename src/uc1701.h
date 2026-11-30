#ifndef UC1701_H
#define UC1701_H

#include <stdbool.h>
#include <stdint.h>

#define UC1701_WIDTH  128u
#define UC1701_HEIGHT 64u

void uc1701_init(void);
void uc1701_clear(void);
void uc1701_flush(void);
void uc1701_set_contrast(uint8_t contrast);
void uc1701_set_all_pixels(bool on);
void uc1701_set_pixel(uint8_t x, uint8_t y, bool on);
void uc1701_draw_rect(uint8_t x, uint8_t y, uint8_t width, uint8_t height,
                      bool on);
void uc1701_draw_char(uint8_t x, uint8_t y, char character, bool on);
void uc1701_draw_text(uint8_t x, uint8_t y, const char *text, bool on);

#endif
