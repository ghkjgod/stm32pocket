#include "system_clock.h"

#include "stm32f103.h"

#define CLOCK_READY_TIMEOUT 1000000u

static uint32_t g_core_clock_hz = 8000000u;
static uint32_t g_apb1_clock_hz = 8000000u;
static uint32_t g_apb2_clock_hz = 8000000u;
static uint32_t g_apb1_timer_clock_hz = 8000000u;

static bool wait_for_mask(volatile uint32_t *reg, uint32_t mask,
                          uint32_t expected)
{
    uint32_t timeout = CLOCK_READY_TIMEOUT;

    while (((*reg & mask) != expected) && (timeout > 0u)) {
        --timeout;
    }
    return timeout > 0u;
}

static void restore_hsi_clock(void)
{
    RCC->CFGR &= ~3u;
    (void)wait_for_mask(&RCC->CFGR, 3u << 2, 0u);
    RCC->CR &= ~(1u << 24);
    RCC->CFGR = 0u;
}

bool system_clock_init(void)
{
    /* Start HSE first; reset-clock HSI remains the safe fallback. */
    RCC->CR |= 1u << 16;
    if (!wait_for_mask(&RCC->CR, 1u << 17, 1u << 17)) {
        return false;
    }

    /* 72 MHz needs prefetch and two flash wait states. */
    FLASH_ACR = (1u << 4) | 2u;
    RCC->CFGR = (4u << 8) |  /* APB1 = HCLK / 2. */
                (2u << 14) | /* ADC = PCLK2 / 6 = 12 MHz. */
                (1u << 16) | /* PLL input = HSE. */
                (7u << 18);  /* PLL multiplier = 9. */
    RCC->CR |= 1u << 24;
    if (!wait_for_mask(&RCC->CR, 1u << 25, 1u << 25)) {
        restore_hsi_clock();
        return false;
    }

    RCC->CFGR = (RCC->CFGR & ~3u) | 2u;
    if (!wait_for_mask(&RCC->CFGR, 3u << 2, 2u << 2)) {
        restore_hsi_clock();
        return false;
    }

    g_core_clock_hz = 72000000u;
    g_apb1_clock_hz = 36000000u;
    g_apb2_clock_hz = 72000000u;
    g_apb1_timer_clock_hz = 72000000u;
    return true;
}

uint32_t system_core_clock_hz(void) { return g_core_clock_hz; }
uint32_t system_apb1_clock_hz(void) { return g_apb1_clock_hz; }
uint32_t system_apb2_clock_hz(void) { return g_apb2_clock_hz; }
uint32_t system_apb1_timer_clock_hz(void)
{
    return g_apb1_timer_clock_hz;
}
