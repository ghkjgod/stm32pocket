#include "debug_uart.h"

#include <stddef.h>
#include <stdint.h>

#include "stm32f103.h"
#include "system_clock.h"

#define USART_SR_PE    (1u << 0)
#define USART_SR_FE    (1u << 1)
#define USART_SR_NE    (1u << 2)
#define USART_SR_ORE   (1u << 3)
#define USART_SR_RXNE  (1u << 5)
#define USART_SR_ERRORS (USART_SR_PE | USART_SR_FE | USART_SR_NE | USART_SR_ORE)

void debug_uart_init(void)
{
    /* PA9: USART1_TX alternate push-pull, PA10: floating input. */
    RCC->APB2ENR |= RCC_APB2ENR_AFIOEN | RCC_APB2ENR_IOPAEN |
                    RCC_APB2ENR_USART1EN;
    GPIOA->CRH = (GPIOA->CRH & ~((0xFu << 4) | (0xFu << 8))) |
                 (0xBu << 4) | (0x4u << 8);

    USART1->BRR = (system_apb2_clock_hz() + 57600u) / 115200u;
    USART1->CR1 = (1u << 13) | (1u << 3) | (1u << 2);
}

void debug_uart_write(const char *text)
{
    const char *cursor = text;

    while (*cursor != '\0') {
        ++cursor;
    }
    debug_uart_write_bytes((const uint8_t *)text, (size_t)(cursor - text));
}

void debug_uart_write_bytes(const uint8_t *data, size_t length)
{
    size_t index;

    for (index = 0u; index < length; ++index) {
        while ((USART1->SR & (1u << 7)) == 0u) {
        }
        USART1->DR = data[index];
    }
}

bool debug_uart_read_byte(uint8_t *value)
{
    const uint32_t status = USART1->SR;

    if ((status & USART_SR_RXNE) != 0u) {
        *value = (uint8_t)USART1->DR;
        return true;
    }
    if ((status & USART_SR_ERRORS) != 0u) {
        /* STM32F1 clears ORE/FE/NE/PE by reading SR followed by DR. */
        const volatile uint32_t discarded = USART1->DR;

        (void)discarded;
    }
    return false;
}
