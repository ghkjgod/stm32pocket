#ifndef LCD_SPI_H
#define LCD_SPI_H

#include <stddef.h>
#include <stdint.h>

/* SPI1 hardware transport: PA5=SCK, PA7=MOSI, mode 0, MSB first. */
void lcd_spi_init(void);
void lcd_spi_write(const uint8_t *data, size_t length);

#endif
