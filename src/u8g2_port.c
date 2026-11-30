#include "u8g2_port.h"

#include <stdint.h>

#include "stm32f103.h"
#include "system_time.h"

#define U8G2_SCK_PIN    5u
#define U8G2_MOSI_PIN   7u
#define U8G2_CS_PIN     0u
#define U8G2_DC_PIN     1u
#define U8G2_RESET_PIN 10u

static u8g2_t g_u8g2;

static void write_pin(gpio_type *port, uint8_t pin, uint8_t level)
{
    port->BSRR = (level != 0u) ? GPIO_PIN_SET(pin) : GPIO_PIN_RESET(pin);
}

static void short_delay(uint32_t iterations)
{
    while (iterations > 0u) {
        __asm volatile ("nop");
        --iterations;
    }
}

static uint8_t board_gpio_and_delay(u8x8_t *u8x8, uint8_t message,
                                    uint8_t argument, void *data)
{
    (void)u8x8;
    (void)data;

    switch (message) {
    case U8X8_MSG_GPIO_AND_DELAY_INIT:
        RCC->APB2ENR |= RCC_APB2ENR_IOPAEN | RCC_APB2ENR_IOPBEN;
        GPIOA->BSRR = GPIO_PIN_RESET(U8G2_SCK_PIN) |
                      GPIO_PIN_RESET(U8G2_MOSI_PIN);
        GPIOB->BSRR = GPIO_PIN_SET(U8G2_CS_PIN) |
                      GPIO_PIN_SET(U8G2_RESET_PIN) |
                      GPIO_PIN_RESET(U8G2_DC_PIN);
        /* PA5/PA7 and PB0/PB1/PB10: 10 MHz general push-pull outputs. */
        GPIOA->CRL = (GPIOA->CRL & ~((0xFu << 20) | (0xFu << 28))) |
                     (0x1u << 20) | (0x1u << 28);
        GPIOB->CRL = (GPIOB->CRL & ~((0xFu << 0) | (0xFu << 4))) |
                     (0x1u << 0) | (0x1u << 4);
        GPIOB->CRH = (GPIOB->CRH & ~(0xFu << 8)) | (0x1u << 8);
        break;
    case U8X8_MSG_DELAY_MILLI:
        system_delay_ms(argument);
        break;
    case U8X8_MSG_DELAY_10MICRO:
        short_delay((uint32_t)argument * 180u);
        break;
    case U8X8_MSG_DELAY_100NANO:
        short_delay((uint32_t)argument * 2u);
        break;
    case U8X8_MSG_GPIO_SPI_CLOCK:
        write_pin(GPIOA, U8G2_SCK_PIN, argument);
        break;
    case U8X8_MSG_GPIO_SPI_DATA:
        write_pin(GPIOA, U8G2_MOSI_PIN, argument);
        break;
    case U8X8_MSG_GPIO_CS:
        write_pin(GPIOB, U8G2_CS_PIN, argument);
        break;
    case U8X8_MSG_GPIO_DC:
        write_pin(GPIOB, U8G2_DC_PIN, argument);
        break;
    case U8X8_MSG_GPIO_RESET:
        write_pin(GPIOB, U8G2_RESET_PIN, argument);
        break;
    default:
        break;
    }
    return 1u;
}

void u8g2_port_init(void)
{
    u8g2_Setup_uc1701_mini12864_f(&g_u8g2, U8G2_R0,
                                   u8x8_byte_4wire_sw_spi,
                                   board_gpio_and_delay);
    u8g2_InitDisplay(&g_u8g2);
    u8g2_SetPowerSave(&g_u8g2, 0u);
    u8g2_ClearBuffer(&g_u8g2);
}

u8g2_t *u8g2_port_context(void)
{
    return &g_u8g2;
}
