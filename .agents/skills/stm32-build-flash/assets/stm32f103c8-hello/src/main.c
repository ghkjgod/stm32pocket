#include <stdint.h>

#define RCC_APB2ENR (*(volatile uint32_t *)0x40021018u)
#define GPIOA_CRH   (*(volatile uint32_t *)0x40010804u)
#define USART1_SR   (*(volatile uint32_t *)0x40013800u)
#define USART1_DR   (*(volatile uint32_t *)0x40013804u)
#define USART1_BRR  (*(volatile uint32_t *)0x40013808u)
#define USART1_CR1  (*(volatile uint32_t *)0x4001380Cu)
#define SYST_CSR    (*(volatile uint32_t *)0xE000E010u)
#define SYST_RVR    (*(volatile uint32_t *)0xE000E014u)
#define SYST_CVR    (*(volatile uint32_t *)0xE000E018u)

static volatile uint32_t g_milliseconds;

void SysTick_Handler(void)
{
    ++g_milliseconds;
}

static void usart1_init(void)
{
    /* AFIO, GPIOA, and USART1 clocks. PA9: AF push-pull; PA10: floating input. */
    RCC_APB2ENR |= (1u << 0) | (1u << 2) | (1u << 14);
    GPIOA_CRH = (GPIOA_CRH & ~((0xFu << 4) | (0xFu << 8))) |
                (0xBu << 4) | (0x4u << 8);

    /* HSI remains at 8 MHz: BRR 0x45 gives approximately 115200 baud. */
    USART1_BRR = 0x45u;
    USART1_CR1 = (1u << 13) | (1u << 3) | (1u << 2);
}

static void usart1_write(const char *text)
{
    while (*text != '\0') {
        while ((USART1_SR & (1u << 7)) == 0u) {
        }
        USART1_DR = (uint32_t)(uint8_t)*text;
        ++text;
    }
}

static void systick_init(void)
{
    SYST_RVR = 8000u - 1u;
    SYST_CVR = 0u;
    SYST_CSR = (1u << 2) | (1u << 1) | (1u << 0);
}

int main(void)
{
    uint32_t next_message;

    usart1_init();
    systick_init();
    usart1_write("Hello, world!\r\n");
    next_message = g_milliseconds + 1000u;

    for (;;) {
        if ((int32_t)(g_milliseconds - next_message) >= 0) {
            usart1_write("Hello, world!\r\n");
            next_message += 1000u;
        }
        __asm volatile ("wfi");
    }
}

