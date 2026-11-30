#include "bsp_adc.h"

#include "stm32f103.h"
#include "system_clock.h"
#include "system_time.h"

#define ADC_CR2_ADON          (1u << 0)
#define ADC_CR2_CAL           (1u << 2)
#define ADC_CR2_RSTCAL        (1u << 3)
#define ADC_CR2_EXTSEL_SW     (7u << 17)
#define ADC_CR2_EXTTRIG       (1u << 20)
#define ADC_CR2_SWSTART       (1u << 22)
#define ADC_SR_EOC            (1u << 1)
#define ADC_CR2_DMA           (1u << 8)
#define ADC_CR2_EXTSEL_T2_CC2 (3u << 17)
#define ADC_AVERAGE_SAMPLES   16u
#define ADC_SAMPLE_PERIOD_MS  1u

static bool g_conversion_active;
static uint32_t g_next_sample_ms;
static uint32_t g_sample_sum;
static uint8_t g_sample_count;
static uint16_t g_raw_value;
static uint16_t g_min_raw;
static uint16_t g_max_raw;
static volatile uint16_t g_scope_buffer[SCOPE_BUFFER_SIZE];
static uint16_t g_scope_display[SCOPE_DISPLAY_POINTS];
static uint16_t g_scope_min;
static uint16_t g_scope_max;
static uint16_t g_scope_average;
static uint32_t g_scope_next_update_ms;

static bool deadline_reached(uint32_t now_ms, uint32_t deadline_ms)
{
    return (int32_t)(now_ms - deadline_ms) >= 0;
}

void bsp_adc_init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN | RCC_APB2ENR_ADC1EN;
    RCC->CFGR = (RCC->CFGR & ~(3u << 14)) | (2u << 14); /* ADC clock /6. */
    GPIOA->CRL &= ~0xFu; /* PA0 analog input. */

    ADC1->CR1 = 0u;
    ADC1->CR2 = ADC_CR2_ADON;
    system_delay_ms(1u);
    ADC1->CR2 |= ADC_CR2_RSTCAL;
    while ((ADC1->CR2 & ADC_CR2_RSTCAL) != 0u) {
    }
    ADC1->CR2 |= ADC_CR2_CAL;
    while ((ADC1->CR2 & ADC_CR2_CAL) != 0u) {
    }
    bsp_adc_stop();
}

void bsp_adc_voltmeter_start(void)
{
    ADC1->CR1 = 0u;
    ADC1->CR2 = ADC_CR2_EXTSEL_SW | ADC_CR2_EXTTRIG | ADC_CR2_ADON;
    ADC1->SMPR1 = 0u;
    ADC1->SMPR2 = 7u; /* Channel 0: 239.5 ADC cycles. */
    ADC1->SQR1 = 0u;
    ADC1->SQR2 = 0u;
    ADC1->SQR3 = 0u;
    g_conversion_active = false;
    g_next_sample_ms = 0u;
    g_sample_sum = 0u;
    g_sample_count = 0u;
    g_raw_value = 0u;
    bsp_adc_voltmeter_reset_range();
}

void bsp_adc_stop(void)
{
    ADC1->CR2 = 0u;
    g_conversion_active = false;
}

bool bsp_adc_voltmeter_update(uint32_t now_ms)
{
    if (g_conversion_active) {
        if ((ADC1->SR & ADC_SR_EOC) == 0u) {
            return false;
        }
        g_sample_sum += (uint16_t)ADC1->DR;
        ++g_sample_count;
        g_conversion_active = false;
        if (g_sample_count >= ADC_AVERAGE_SAMPLES) {
            g_raw_value = (uint16_t)(g_sample_sum / ADC_AVERAGE_SAMPLES);
            if (g_raw_value < g_min_raw) {
                g_min_raw = g_raw_value;
            }
            if (g_raw_value > g_max_raw) {
                g_max_raw = g_raw_value;
            }
            g_sample_sum = 0u;
            g_sample_count = 0u;
            return true;
        }
    }

    if (!g_conversion_active && deadline_reached(now_ms, g_next_sample_ms)) {
        ADC1->CR2 |= ADC_CR2_SWSTART;
        g_conversion_active = true;
        g_next_sample_ms = now_ms + ADC_SAMPLE_PERIOD_MS;
    }
    return false;
}

void bsp_adc_voltmeter_reset_range(void)
{
    g_min_raw = 4095u;
    g_max_raw = 0u;
}

uint16_t bsp_adc_raw(void) { return g_raw_value; }
uint16_t bsp_adc_min_raw(void) { return (g_min_raw <= 4095u) ? g_min_raw : 0u; }
uint16_t bsp_adc_max_raw(void) { return g_max_raw; }

uint16_t bsp_adc_raw_to_mv(uint16_t raw)
{
    return (uint16_t)(((uint32_t)raw * 3300u + 2047u) / 4095u);
}

void bsp_scope_start(void)
{
    RCC->AHBENR |= RCC_AHBENR_DMA1EN;
    RCC->APB1ENR |= RCC_APB1ENR_TIM2EN;
    GPIOA->CRL &= ~0xFu;

    TIM2->CR1 = 0u;
    TIM2->PSC = (system_apb1_timer_clock_hz() / 1000000u) - 1u;
    TIM2->ARR = 99u; /* 10 kHz period. */
    TIM2->CCR2 = 50u;
    /* Enable CH2 as an internal output-compare source for ADC EXTSEL.
     * PA1 remains an input, so this does not drive the physical TIM2_CH2 pin. */
    TIM2->CCMR1 = (3u << 12); /* OC2 toggle on compare match. */
    TIM2->CCER = (1u << 4);   /* CC2 compare channel enable. */
    TIM2->EGR = 1u;

    DMA1_CHANNEL1->CCR = 0u;
    DMA1->IFCR = 0x0Fu;
    DMA1_CHANNEL1->CPAR = (uint32_t)(uintptr_t)&ADC1->DR;
    DMA1_CHANNEL1->CMAR = (uint32_t)(uintptr_t)g_scope_buffer;
    DMA1_CHANNEL1->CNDTR = SCOPE_BUFFER_SIZE;
    DMA1_CHANNEL1->CCR = (2u << 12) | (1u << 10) | (1u << 8) |
                         (1u << 7) | (1u << 5) | 1u;

    ADC1->CR1 = 0u;
    ADC1->SMPR1 = 0u;
    ADC1->SMPR2 = 5u; /* Channel 0: 55.5 cycles. */
    ADC1->SQR1 = 0u;
    ADC1->SQR2 = 0u;
    ADC1->SQR3 = 0u;
    /* STM32F1 requires the ADC to be enabled and allowed to stabilize before
     * EXTTRIG is armed.  Setting ADON and EXTTRIG in the same first write can
     * leave the regular group unarmed, so TIM2 events never generate DMA
     * requests.  This mirrors the ordering used by ST's F1 ADC driver. */
    ADC1->CR2 = ADC_CR2_DMA | ADC_CR2_EXTSEL_T2_CC2 | ADC_CR2_ADON;
    system_delay_ms(1u);
    ADC1->SR = 0u;
    ADC1->CR2 |= ADC_CR2_EXTTRIG;
    TIM2->CR1 = 1u;
    g_scope_next_update_ms = 0u;
}

void bsp_scope_stop(void)
{
    TIM2->CR1 = 0u;
    ADC1->CR2 = 0u;
    DMA1_CHANNEL1->CCR = 0u;
}

bool bsp_scope_update(uint32_t now_ms)
{
    uint32_t sum = 0u;
    uint16_t minimum = 4095u;
    uint16_t maximum = 0u;
    uint16_t index;

    if (!deadline_reached(now_ms, g_scope_next_update_ms)) {
        return false;
    }
    g_scope_next_update_ms = now_ms + 50u;
    for (index = 0u; index < SCOPE_BUFFER_SIZE; ++index) {
        const uint16_t value = g_scope_buffer[index];

        sum += value;
        if (value < minimum) {
            minimum = value;
        }
        if (value > maximum) {
            maximum = value;
        }
        if ((index & 1u) != 0u) {
            g_scope_display[index >> 1u] =
                (uint16_t)((g_scope_buffer[index - 1u] + value) / 2u);
        }
    }
    g_scope_min = minimum;
    g_scope_max = maximum;
    g_scope_average = (uint16_t)(sum / SCOPE_BUFFER_SIZE);
    return true;
}

const uint16_t *bsp_scope_display_buffer(void) { return g_scope_display; }
uint16_t bsp_scope_min_raw(void) { return g_scope_min; }
uint16_t bsp_scope_max_raw(void) { return g_scope_max; }
uint16_t bsp_scope_average_raw(void) { return g_scope_average; }
