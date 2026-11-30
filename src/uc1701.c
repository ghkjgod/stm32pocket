#include "uc1701.h"

#include <stddef.h>

#include "font5x7.h"
#include "lcd_spi.h"
#include "stm32f103.h"
#include "system_time.h"
#include "uc1701_config.h"

static uint8_t g_framebuffer[UC1701_WIDTH * (UC1701_HEIGHT / 8u)];

static void cs_high(void)
{
    GPIOB->BSRR = GPIO_PIN_SET(UC1701_CS_PIN);
}

static void cs_low(void)
{
    GPIOB->BSRR = GPIO_PIN_RESET(UC1701_CS_PIN);
}

static void dc_command(void)
{
    GPIOB->BSRR = GPIO_PIN_RESET(UC1701_DC_PIN);
}

static void dc_data(void)
{
    GPIOB->BSRR = GPIO_PIN_SET(UC1701_DC_PIN);
}

static void write_commands(const uint8_t *commands, size_t length)
{
    cs_low();
    dc_command();
    lcd_spi_write(commands, length);
    cs_high();
}

static void write_command(uint8_t command)
{
    write_commands(&command, 1u);
}

static void configure_control_pins(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_IOPBEN;

    /* Preload inactive levels before changing the pins to outputs. */
    GPIOB->BSRR = GPIO_PIN_SET(UC1701_CS_PIN) |
                  GPIO_PIN_SET(UC1701_RESET_PIN) |
                  GPIO_PIN_RESET(UC1701_DC_PIN);

    /* PB0 (CS), PB1 (DC), PB10 (RESET): 2 MHz general push-pull outputs. */
    GPIOB->CRL = (GPIOB->CRL & ~((0xFu << 0) | (0xFu << 4))) |
                 (0x2u << 0) | (0x2u << 4);
    GPIOB->CRH = (GPIOB->CRH & ~(0xFu << 8)) | (0x2u << 8);

}

void uc1701_init(void)
{
    static const uint8_t u8g2_init_commands[] = {
        0xE2u, /* Software reset. */
        0xAEu, /* Display off. */
        0x40u, /* Display start line 0. */
        UC1701_SEG_DIRECTION_COMMAND,
        UC1701_COM_DIRECTION_COMMAND,
        0xA6u, /* Normal display. */
        0xA2u, /* 1/9 bias. */
        0x2Fu, /* All power-control circuits on. */
        0xF8u, 0x00u, /* Booster ratio 4x. */
        UC1701_RESISTOR_RATIO_COMMAND,
        0x81u, UC1701_DEFAULT_CONTRAST,
        0xACu, /* Static indicator off. */
        0xAEu, /* Display off. */
        0xA5u, /* All pixels on: enter power-save state with display off. */
    };
    static const uint8_t wake_commands[] = {0xA4u, 0xAFu};

    configure_control_pins();

    /* U8g2 specifies >=1 ms reset pulse and >=6 ms post-reset wait. */
    GPIOB->BSRR = GPIO_PIN_RESET(UC1701_RESET_PIN);
    system_delay_ms(2u);
    GPIOB->BSRR = GPIO_PIN_SET(UC1701_RESET_PIN);
    system_delay_ms(10u);

    /* Exact U8g2 UC1701 MINI12864 initialization, kept in one CS transfer. */
    write_commands(u8g2_init_commands, sizeof(u8g2_init_commands));

    uc1701_clear();
    uc1701_flush();
    write_commands(wake_commands, sizeof(wake_commands));
}

void uc1701_clear(void)
{
    size_t index;

    for (index = 0u; index < sizeof(g_framebuffer); ++index) {
        g_framebuffer[index] = 0u;
    }
}

void uc1701_flush(void)
{
    uint8_t page;

    for (page = 0u; page < (UC1701_HEIGHT / 8u); ++page) {
        const uint8_t column = UC1701_COLUMN_OFFSET;
        const uint8_t commands[] = {
            (uint8_t)(0xB0u | page),
            (uint8_t)(0x10u | (column >> 4u)),
            (uint8_t)(column & 0x0Fu),
        };

        cs_low();
        dc_command();
        lcd_spi_write(commands, sizeof(commands));
        dc_data();
        lcd_spi_write(&g_framebuffer[(size_t)page * UC1701_WIDTH],
                      UC1701_WIDTH);
        cs_high();
    }
}

void uc1701_set_contrast(uint8_t contrast)
{
    const uint8_t commands[] = {0x81u, (uint8_t)(contrast & 0x3Fu)};

    write_commands(commands, sizeof(commands));
}

void uc1701_set_all_pixels(bool on)
{
    write_command(on ? 0xA5u : 0xA4u);
}

void uc1701_set_pixel(uint8_t x, uint8_t y, bool on)
{
    size_t index;
    uint8_t mask;

    if ((x >= UC1701_WIDTH) || (y >= UC1701_HEIGHT)) {
        return;
    }

    index = ((size_t)(y >> 3u) * UC1701_WIDTH) + x;
    mask = (uint8_t)(1u << (y & 7u));
    if (on) {
        g_framebuffer[index] |= mask;
    } else {
        g_framebuffer[index] &= (uint8_t)~mask;
    }
}

void uc1701_draw_rect(uint8_t x, uint8_t y, uint8_t width, uint8_t height,
                      bool on)
{
    uint16_t x_end;
    uint16_t y_end;
    uint16_t position;

    if ((width == 0u) || (height == 0u)) {
        return;
    }

    x_end = (uint16_t)x + width - 1u;
    y_end = (uint16_t)y + height - 1u;
    for (position = x; position <= x_end; ++position) {
        uc1701_set_pixel((uint8_t)position, y, on);
        uc1701_set_pixel((uint8_t)position, (uint8_t)y_end, on);
    }
    for (position = y; position <= y_end; ++position) {
        uc1701_set_pixel(x, (uint8_t)position, on);
        uc1701_set_pixel((uint8_t)x_end, (uint8_t)position, on);
    }
}

void uc1701_draw_char(uint8_t x, uint8_t y, char character, bool on)
{
    const uint8_t *glyph = font5x7_get(character);
    uint8_t column;
    uint8_t row;

    for (column = 0u; column < 5u; ++column) {
        for (row = 0u; row < 7u; ++row) {
            if ((glyph[column] & (1u << row)) != 0u) {
                uc1701_set_pixel((uint8_t)(x + column), (uint8_t)(y + row), on);
            }
        }
    }
}

void uc1701_draw_text(uint8_t x, uint8_t y, const char *text, bool on)
{
    while ((*text != '\0') && (x <= (UC1701_WIDTH - 5u))) {
        uc1701_draw_char(x, y, *text, on);
        x = (uint8_t)(x + 6u);
        ++text;
    }
}
