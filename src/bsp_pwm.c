#include "bsp_pwm.h"

#include "stm32f103.h"
#include "system_clock.h"

#define PWM_MIN_HZ         1u
#define PWM_MAX_HZ         100000u

static uint32_t g_frequency_hz;
static uint32_t g_actual_frequency_hz;
static uint8_t g_duty_percent;
static bool g_running;
static uint16_t g_servo_angle_degrees;
static uint16_t g_servo_pulse_us;

static void configure_pin_output_low(void)
{
    GPIOB->BRR = 1u << 6;
    GPIOB->CRL = (GPIOB->CRL & ~(0xFu << 24)) | (0x2u << 24);
}

static void configure_pin_pwm(void)
{
    GPIOB->CRL = (GPIOB->CRL & ~(0xFu << 24)) | (0xBu << 24);
}

static void apply_timer(void)
{
    const uint32_t timer_clock_hz = system_apb1_timer_clock_hz();
    uint32_t compare;
    uint32_t divider;
    uint32_t period;
    uint32_t prescaler;

    divider = (uint32_t)(((uint64_t)timer_clock_hz +
              (((uint64_t)g_frequency_hz * 65536u) - 1u)) /
              ((uint64_t)g_frequency_hz * 65536u));
    if (divider < 1u) {
        divider = 1u;
    } else if (divider > 65536u) {
        divider = 65536u;
    }
    prescaler = divider - 1u;
    period = (timer_clock_hz +
             (((prescaler + 1u) * g_frequency_hz) / 2u)) /
             ((prescaler + 1u) * g_frequency_hz);
    if (period < 2u) {
        period = 2u;
    } else if (period > 65536u) {
        period = 65536u;
    }

    TIM4->PSC = prescaler;
    TIM4->ARR = period - 1u;
    compare = ((period * g_duty_percent) + 50u) / 100u;
    if (compare == 0u) {
        compare = 1u;
    } else if (compare >= period) {
        compare = period - 1u;
    }
    TIM4->CCR1 = compare;
    TIM4->EGR = 1u;
    g_actual_frequency_hz = timer_clock_hz /
                            ((prescaler + 1u) * period);
}

static void apply_servo_timer(void)
{
    const uint32_t timer_clock_hz = system_apb1_timer_clock_hz();
    uint32_t divider = timer_clock_hz / 1000000u;
    uint32_t timer_tick_hz;
    uint32_t period_ticks;
    uint32_t compare_ticks;

    if (divider == 0u) {
        divider = 1u;
    }
    timer_tick_hz = timer_clock_hz / divider;
    period_ticks = (timer_tick_hz + 25u) / 50u;
    compare_ticks = (uint32_t)((((uint64_t)g_servo_pulse_us *
                    timer_tick_hz) + 500000u) / 1000000u);
    if (period_ticks < 2u) {
        period_ticks = 2u;
    } else if (period_ticks > 65536u) {
        period_ticks = 65536u;
    }
    if (compare_ticks == 0u) {
        compare_ticks = 1u;
    } else if (compare_ticks >= period_ticks) {
        compare_ticks = period_ticks - 1u;
    }

    TIM4->PSC = divider - 1u;
    TIM4->ARR = period_ticks - 1u;
    TIM4->CCR1 = compare_ticks;
    TIM4->EGR = 1u;
    g_actual_frequency_hz = timer_tick_hz / period_ticks;
}

void bsp_pwm_init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_AFIOEN | RCC_APB2ENR_IOPBEN;
    RCC->APB1ENR |= RCC_APB1ENR_TIM4EN;
    TIM4->CR1 = 0u;
    TIM4->CCER = 0u;
    TIM4->CCMR1 = (6u << 4) | (1u << 3);
    g_frequency_hz = 1000u;
    g_duty_percent = 50u;
    g_servo_angle_degrees = 90u;
    g_servo_pulse_us = 1500u;
    g_running = false;
    apply_timer();
    configure_pin_output_low();
}

void bsp_pwm_set(uint32_t frequency_hz, uint8_t duty_percent)
{
    if (frequency_hz < PWM_MIN_HZ) {
        frequency_hz = PWM_MIN_HZ;
    } else if (frequency_hz > PWM_MAX_HZ) {
        frequency_hz = PWM_MAX_HZ;
    }
    if (duty_percent < 1u) {
        duty_percent = 1u;
    } else if (duty_percent > 99u) {
        duty_percent = 99u;
    }
    g_frequency_hz = frequency_hz;
    g_duty_percent = duty_percent;
    apply_timer();
}

void bsp_servo_set_angle(uint16_t angle_degrees)
{
    if (angle_degrees > 180u) {
        angle_degrees = 180u;
    }
    g_servo_angle_degrees = angle_degrees;
    g_servo_pulse_us =
        (uint16_t)(1000u + (((uint32_t)angle_degrees * 1000u) / 180u));
    apply_servo_timer();
}

void bsp_pwm_start(void)
{
    configure_pin_pwm();
    TIM4->CCER = 1u;
    TIM4->CR1 = (1u << 7) | 1u;
    g_running = true;
}

void bsp_pwm_stop(void)
{
    TIM4->CR1 = 0u;
    TIM4->CCER = 0u;
    configure_pin_output_low();
    g_running = false;
}

bool bsp_pwm_is_running(void) { return g_running; }
uint32_t bsp_pwm_frequency_hz(void) { return g_frequency_hz; }
uint32_t bsp_pwm_actual_frequency_hz(void) { return g_actual_frequency_hz; }
uint8_t bsp_pwm_duty_percent(void) { return g_duty_percent; }
uint16_t bsp_servo_angle_degrees(void) { return g_servo_angle_degrees; }
uint16_t bsp_servo_pulse_us(void) { return g_servo_pulse_us; }
