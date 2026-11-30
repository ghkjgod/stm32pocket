#include "bsp_freq.h"

#include <stdbool.h>

#include "stm32f103.h"
#include "system_clock.h"
#include "system_time.h"

#define TIM3_IRQ_NUMBER       29u
#define TIMER_OVERFLOW_TICKS  65536u
#define SIGNAL_TIMEOUT_MS     1500u
#define MIN_PERIOD_TICKS      2u
#define MAX_PERIOD_TICKS      1100000u

static volatile uint32_t g_timer_epoch;
static volatile uint32_t g_last_rising_time;
static volatile uint32_t g_period_ticks;
static volatile uint32_t g_high_ticks;
static volatile uint32_t g_last_capture_ms;
static volatile bool g_have_rising;
static volatile bool g_have_period;
static volatile bool g_capture_overrun;
static FreqStatus_t g_status;

static uint32_t extended_capture(uint16_t capture, uint16_t counter,
                                 uint32_t status)
{
    uint32_t epoch = g_timer_epoch;

    if (((status & 1u) != 0u) && (capture <= counter)) {
        epoch += TIMER_OVERFLOW_TICKS;
    }
    return epoch + capture;
}

void bsp_freq_start(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN;
    RCC->APB1ENR |= RCC_APB1ENR_TIM3EN;
    GPIOA->CRL = (GPIOA->CRL & ~(0xFu << 24)) | (0x4u << 24);

    TIM3->CR1 = 0u;
    TIM3->PSC = (system_apb1_timer_clock_hz() / 1000000u) - 1u;
    TIM3->ARR = 0xFFFFu;
    TIM3->CCMR1 = (1u << 0) | (2u << 8); /* CH1 direct, CH2 indirect TI1. */
    TIM3->CCER = (1u << 0) | (1u << 4) | (1u << 5); /* Rise + fall. */
    TIM3->DIER = (1u << 0) | (1u << 1) | (1u << 2);
    TIM3->CNT = 0u;
    TIM3->EGR = 1u;
    TIM3->SR = 0u;

    g_timer_epoch = 0u;
    g_last_rising_time = 0u;
    g_period_ticks = 0u;
    g_high_ticks = 0u;
    g_last_capture_ms = system_millis();
    g_have_rising = false;
    g_have_period = false;
    g_capture_overrun = false;
    g_status = FREQ_STATUS_NO_SIGNAL;

    NVIC_ICPR0 = 1u << TIM3_IRQ_NUMBER;
    NVIC_ISER0 = 1u << TIM3_IRQ_NUMBER;
    TIM3->CR1 = 1u;
}

void bsp_freq_stop(void)
{
    TIM3->CR1 = 0u;
    TIM3->DIER = 0u;
    NVIC_ICER0 = 1u << TIM3_IRQ_NUMBER;
    NVIC_ICPR0 = 1u << TIM3_IRQ_NUMBER;
}

void bsp_freq_update(uint32_t now_ms)
{
    const uint32_t period = g_period_ticks;

    if ((uint32_t)(now_ms - g_last_capture_ms) > SIGNAL_TIMEOUT_MS) {
        g_status = FREQ_STATUS_NO_SIGNAL;
    } else if (g_capture_overrun || (g_have_period &&
               (period < MIN_PERIOD_TICKS))) {
        g_status = FREQ_STATUS_TOO_HIGH;
    } else if (g_have_period && (period > MAX_PERIOD_TICKS)) {
        g_status = FREQ_STATUS_TOO_LOW;
    } else if (g_have_period && (period > 0u)) {
        g_status = FREQ_STATUS_VALID;
    } else {
        g_status = FREQ_STATUS_NO_SIGNAL;
    }
}

FreqStatus_t bsp_freq_status(void) { return g_status; }

uint32_t bsp_freq_millihz(void)
{
    const uint32_t period = g_period_ticks;

    return (period > 0u) ? (1000000000u / period) : 0u;
}

uint32_t bsp_freq_period_us(void) { return g_period_ticks; }

uint16_t bsp_freq_duty_permille(void)
{
    const uint32_t period = g_period_ticks;
    const uint32_t high = g_high_ticks;

    if ((period == 0u) || (high > period)) {
        return 0u;
    }
    return (uint16_t)((high * 1000u) / period);
}

void TIM3_IRQHandler(void)
{
    const uint32_t status = TIM3->SR;
    const uint16_t counter = (uint16_t)TIM3->CNT;

    if ((status & (1u << 1)) != 0u) {
        const uint32_t capture = extended_capture((uint16_t)TIM3->CCR1,
                                                  counter, status);

        if (g_have_rising) {
            g_period_ticks = capture - g_last_rising_time;
            g_have_period = true;
            if ((status & (1u << 9)) == 0u) {
                g_capture_overrun = false;
            }
        }
        g_last_rising_time = capture;
        g_last_capture_ms = system_millis();
        g_have_rising = true;
    }
    if ((status & (1u << 2)) != 0u) {
        const uint32_t capture = extended_capture((uint16_t)TIM3->CCR2,
                                                  counter, status);

        if (g_have_rising && (capture >= g_last_rising_time)) {
            g_high_ticks = capture - g_last_rising_time;
        }
        g_last_capture_ms = system_millis();
    }
    if ((status & ((1u << 9) | (1u << 10))) != 0u) {
        g_capture_overrun = true;
    }
    if ((status & 1u) != 0u) {
        g_timer_epoch += TIMER_OVERFLOW_TICKS;
    }
    TIM3->SR = 0u;
}
