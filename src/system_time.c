#include "system_time.h"

#include "stm32f103.h"
#include "system_clock.h"

static volatile uint32_t g_milliseconds;

void SysTick_Handler(void)
{
    ++g_milliseconds;
}

void system_time_init(void)
{
    SYST_RVR = (system_core_clock_hz() / 1000u) - 1u;
    SYST_CVR = 0u;
    SYST_CSR = (1u << 2) | (1u << 1) | (1u << 0);
}

uint32_t system_millis(void)
{
    return g_milliseconds;
}

void system_delay_ms(uint32_t milliseconds)
{
    const uint32_t start = system_millis();

    while ((uint32_t)(system_millis() - start) < milliseconds) {
        __asm volatile ("wfi");
    }
}
