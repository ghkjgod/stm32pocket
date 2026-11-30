#include "lcd_spi.h"

#include "stm32f103.h"

#define SPI_SR_RXNE (1u << 0)
#define SPI_SR_TXE  (1u << 1)
#define SPI_SR_BSY  (1u << 7)

#define SPI_CR1_MSTR (1u << 2)
#define SPI_CR1_BR_DIV4 (1u << 3)
#define SPI_CR1_SPE  (1u << 6)
#define SPI_CR1_SSI  (1u << 8)
#define SPI_CR1_SSM  (1u << 9)

void lcd_spi_init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN | RCC_APB2ENR_SPI1EN;

    /* PA5=SCK and PA7=MOSI: 10 MHz alternate-function push-pull. */
    GPIOA->CRL = (GPIOA->CRL & ~((0xFu << 20) | (0xFu << 28))) |
                 (0x9u << 20) | (0x9u << 28);

    /*
     * APB2 is the reset 8 MHz HSI clock, so BR=/4 gives 2 MHz.
     * CPOL=0, CPHA=0, DFF=0 and LSBFIRST=0 select 8-bit SPI mode 0,
     * MSB first. CS remains under software control in the UC1701 driver.
     */
    SPI1->CR1 = SPI_CR1_MSTR | SPI_CR1_BR_DIV4 |
                SPI_CR1_SSI | SPI_CR1_SSM;
    SPI1->CR2 = 0u;
    SPI1->CR1 |= SPI_CR1_SPE;
}

void lcd_spi_write(const uint8_t *data, size_t length)
{
    size_t index;

    for (index = 0u; index < length; ++index) {
        while ((SPI1->SR & SPI_SR_TXE) == 0u) {
        }
        *(volatile uint8_t *)&SPI1->DR = data[index];

        /* Drain received bytes so a long framebuffer transfer cannot overrun. */
        while ((SPI1->SR & SPI_SR_RXNE) == 0u) {
        }
        (void)*(volatile uint8_t *)&SPI1->DR;
    }

    /* The caller may deassert CS immediately after return. */
    while ((SPI1->SR & SPI_SR_TXE) == 0u) {
    }
    while ((SPI1->SR & SPI_SR_BSY) != 0u) {
    }
}
