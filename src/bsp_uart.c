#include "bsp_uart.h"

#include <stddef.h>

#include "ringbuffer.h"
#include "stm32f103.h"
#include "system_clock.h"

#define USART_SR_PE         (1u << 0)
#define USART_SR_FE         (1u << 1)
#define USART_SR_NE         (1u << 2)
#define USART_SR_ORE        (1u << 3)
#define USART_SR_RXNE       (1u << 5)
#define USART_SR_TXE        (1u << 7)
#define USART_CR1_RE        (1u << 2)
#define USART_CR1_TE        (1u << 3)
#define USART_CR1_RXNEIE    (1u << 5)
#define USART_CR1_TXEIE     (1u << 7)
#define USART_CR1_UE        (1u << 13)
#define USART2_IRQ_NUMBER   38u
#define AUTOBAUD_TIMER_HZ   36000000u
#define AUTOBAUD_EDGE_COUNT 49u
#define AUTOBAUD_INTERVAL_COUNT (AUTOBAUD_EDGE_COUNT - 1u)
#define AUTOBAUD_TIMEOUT_MS 3000u
#define AUTOBAUD_MIN_INLIERS 16u
#define AUTOBAUD_MAX_ERROR_PERMILLE 50u
#define TIM_DIER_CC4DE      (1u << 12)
#define TIM_CCER_CC4E       (1u << 12)
#define DMA_CHANNEL7_FLAGS  (0x0Fu << 24)

static uint8_t g_uart2_storage[UART_RX_BUF_SIZE + 1u];
static RingBuffer_t g_uart2_rx_buffer;
static uint8_t g_uart2_tx_storage[UART_TX_BUF_SIZE + 1u];
static RingBuffer_t g_uart2_tx_buffer;
static volatile uint32_t g_rx_count;
static volatile uint32_t g_tx_count;
static volatile uint32_t g_drop_count;
static volatile uint32_t g_tx_drop_count;
static volatile uint32_t g_error_count;
static uint32_t g_baud_rate;
static volatile uint16_t g_autobaud_edges[AUTOBAUD_EDGE_COUNT];
static UartAutoBaudStatus_t g_autobaud_status;
static UartAutoBaudResult_t g_autobaud_result;
static uint32_t g_autobaud_deadline_ms;
static uint32_t g_autobaud_previous_baud;

static const uint32_t g_autobaud_candidates[] = {
    1200u, 2400u, 4800u, 9600u, 19200u, 38400u,
    57600u, 115200u, 230400u, 460800u, 921600u,
};

static bool deadline_reached(uint32_t now_ms, uint32_t deadline_ms)
{
    return (int32_t)(now_ms - deadline_ms) >= 0;
}

static void autobaud_release_capture(void)
{
    TIM2->CR1 = 0u;
    TIM2->DIER = 0u;
    TIM2->CCER = 0u;
    TIM2->CCMR2 = 0u;
    TIM2->SR = 0u;
    DMA1_CHANNEL7->CCR = 0u;
    DMA1->IFCR = DMA_CHANNEL7_FLAGS;
    RCC->APB1ENR &= ~RCC_APB1ENR_TIM2EN;
}

static void sort_intervals(uint16_t *values, uint8_t count)
{
    uint8_t index;

    for (index = 1u; index < count; ++index) {
        const uint16_t value = values[index];
        uint8_t position = index;

        while ((position > 0u) && (values[position - 1u] > value)) {
            values[position] = values[position - 1u];
            --position;
        }
        values[position] = value;
    }
}

static bool autobaud_analyze(UartAutoBaudResult_t *result)
{
    uint16_t intervals[AUTOBAUD_INTERVAL_COUNT];
    uint8_t valid_count = 0u;
    uint8_t inlier_count = 0u;
    uint8_t index;
    uint16_t median;
    uint16_t tolerance;
    uint64_t interval_sum = 0u;
    uint32_t best_baud = 0u;
    uint16_t best_error = 0xFFFFu;

    for (index = 1u; index < AUTOBAUD_EDGE_COUNT; ++index) {
        const uint16_t interval =
            (uint16_t)(g_autobaud_edges[index] - g_autobaud_edges[index - 1u]);

        if (interval != 0u) {
            intervals[valid_count++] = interval;
        }
    }
    if (valid_count < AUTOBAUD_MIN_INLIERS) {
        return false;
    }

    sort_intervals(intervals, valid_count);
    median = intervals[valid_count / 2u];
    tolerance = (uint16_t)((median / 8u) + 1u); /* Robust +/-12.5%. */
    for (index = 0u; index < valid_count; ++index) {
        const uint16_t value = intervals[index];
        const uint16_t difference = (value > median) ?
                                    (uint16_t)(value - median) :
                                    (uint16_t)(median - value);

        if (difference <= tolerance) {
            interval_sum += value;
            ++inlier_count;
        }
    }
    if (inlier_count < AUTOBAUD_MIN_INLIERS) {
        return false;
    }

    for (index = 0u; index <
         (sizeof(g_autobaud_candidates) / sizeof(g_autobaud_candidates[0]));
         ++index) {
        const uint32_t candidate = g_autobaud_candidates[index];
        const uint64_t measured_scaled = interval_sum * candidate;
        const uint64_t ideal_scaled =
            (uint64_t)(2u * AUTOBAUD_TIMER_HZ) * inlier_count;
        const uint64_t difference = (measured_scaled > ideal_scaled) ?
                                    (measured_scaled - ideal_scaled) :
                                    (ideal_scaled - measured_scaled);
        const uint16_t error = (uint16_t)((difference * 1000u +
                                (ideal_scaled / 2u)) / ideal_scaled);

        if (error < best_error) {
            best_error = error;
            best_baud = candidate;
        }
    }

    result->baud_rate = best_baud;
    result->error_permille = best_error;
    result->inlier_count = inlier_count;
    result->confidence_percent =
        (uint8_t)(((uint16_t)inlier_count * 100u) / valid_count);
    if (result->confidence_percent > best_error) {
        result->confidence_percent =
            (uint8_t)(result->confidence_percent - best_error);
    } else {
        result->confidence_percent = 0u;
    }
    return best_error <= AUTOBAUD_MAX_ERROR_PERMILLE;
}

static uint32_t baud_divider(uint32_t baud_rate)
{
    uint32_t divider = (system_apb1_clock_hz() + (baud_rate / 2u)) /
                       baud_rate;

    if (divider < 16u) {
        divider = 16u;
    }
    return divider;
}

void bsp_uart2_init(uint32_t baud_rate)
{
    RCC->APB2ENR |= RCC_APB2ENR_AFIOEN | RCC_APB2ENR_IOPAEN;
    RCC->APB1ENR |= RCC_APB1ENR_USART2EN;

    /* PA2=USART2_TX alternate push-pull, PA3=RX floating input. */
    GPIOA->CRL = (GPIOA->CRL & ~((0xFu << 8) | (0xFu << 12))) |
                 (0xBu << 8) | (0x4u << 12);
    ringbuffer_init(&g_uart2_rx_buffer, g_uart2_storage,
                    (uint16_t)sizeof(g_uart2_storage));
    ringbuffer_init(&g_uart2_tx_buffer, g_uart2_tx_storage,
                    (uint16_t)sizeof(g_uart2_tx_storage));
    g_rx_count = 0u;
    g_tx_count = 0u;
    g_drop_count = 0u;
    g_tx_drop_count = 0u;
    g_error_count = 0u;
    g_autobaud_status = UART_AUTOBAUD_IDLE;

    USART2->CR1 = 0u;
    USART2->CR2 = 0u;
    USART2->CR3 = 0u;
    bsp_uart2_set_baud(baud_rate);
    NVIC_ICPR1 = 1u << (USART2_IRQ_NUMBER - 32u);
    NVIC_ISER1 = 1u << (USART2_IRQ_NUMBER - 32u);
}

void bsp_uart2_set_baud(uint32_t baud_rate)
{
    const bool tx_pending = ringbuffer_count(&g_uart2_tx_buffer) != 0u;

    USART2->CR1 = 0u;
    USART2->BRR = baud_divider(baud_rate);
    USART2->CR1 = USART_CR1_UE | USART_CR1_RE | USART_CR1_TE |
                  USART_CR1_RXNEIE | (tx_pending ? USART_CR1_TXEIE : 0u);
    g_baud_rate = baud_rate;
    NVIC_ICPR1 = 1u << (USART2_IRQ_NUMBER - 32u);
    NVIC_ISER1 = 1u << (USART2_IRQ_NUMBER - 32u);
}

void bsp_uart2_stop(void)
{
    if (g_autobaud_status == UART_AUTOBAUD_DETECTING) {
        autobaud_release_capture();
    }
    g_autobaud_status = UART_AUTOBAUD_IDLE;
    USART2->CR1 = 0u;
    NVIC_ICER1 = 1u << (USART2_IRQ_NUMBER - 32u);
    NVIC_ICPR1 = 1u << (USART2_IRQ_NUMBER - 32u);
}

bool bsp_uart2_read(uint8_t *value)
{
    return ringbuffer_read(&g_uart2_rx_buffer, value);
}

bool bsp_uart2_write(const uint8_t *data, uint16_t length)
{
    uint16_t index;
    const uint16_t pending = ringbuffer_count(&g_uart2_tx_buffer);
    const uint16_t free_bytes = (uint16_t)(UART_TX_BUF_SIZE - pending);

    if ((data == NULL) && (length != 0u)) {
        return false;
    }
    if (length > free_bytes) {
        g_tx_drop_count += length;
        return false;
    }
    for (index = 0u; index < length; ++index) {
        (void)ringbuffer_write_isr(&g_uart2_tx_buffer, data[index]);
    }
    if (length != 0u) {
        USART2->CR1 |= USART_CR1_TXEIE;
    }
    return true;
}

bool bsp_uart2_write_text(const char *text)
{
    uint16_t length = 0u;

    if (text == NULL) {
        return false;
    }
    while ((text[length] != '\0') && (length < UART_TX_BUF_SIZE)) {
        ++length;
    }
    if (text[length] != '\0') {
        g_tx_drop_count += (uint32_t)length + 1u;
        return false;
    }
    return bsp_uart2_write((const uint8_t *)text, length);
}

void bsp_uart2_clear(void) { ringbuffer_clear(&g_uart2_rx_buffer); }
uint16_t bsp_uart2_pending(void) { return ringbuffer_count(&g_uart2_rx_buffer); }
uint16_t bsp_uart2_tx_pending(void) { return ringbuffer_count(&g_uart2_tx_buffer); }
uint32_t bsp_uart2_rx_count(void) { return g_rx_count; }
uint32_t bsp_uart2_tx_count(void) { return g_tx_count; }
uint32_t bsp_uart2_drop_count(void) { return g_drop_count; }
uint32_t bsp_uart2_tx_drop_count(void) { return g_tx_drop_count; }
uint32_t bsp_uart2_error_count(void) { return g_error_count; }
uint32_t bsp_uart2_baud(void) { return g_baud_rate; }

void bsp_uart2_autobaud_start(uint32_t now_ms)
{
    uint32_t divider;

    if (g_autobaud_status == UART_AUTOBAUD_DETECTING) {
        autobaud_release_capture();
    }
    g_autobaud_previous_baud = g_baud_rate;
    g_autobaud_result.baud_rate = 0u;
    g_autobaud_result.error_permille = 0u;
    g_autobaud_result.confidence_percent = 0u;
    g_autobaud_result.inlier_count = 0u;
    bsp_uart2_clear();
    ringbuffer_clear(&g_uart2_tx_buffer);

    USART2->CR1 = 0u;
    NVIC_ICER1 = 1u << (USART2_IRQ_NUMBER - 32u);
    NVIC_ICPR1 = 1u << (USART2_IRQ_NUMBER - 32u);

    RCC->AHBENR |= RCC_AHBENR_DMA1EN;
    RCC->APB1ENR |= RCC_APB1ENR_TIM2EN;
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN;
    GPIOA->CRL = (GPIOA->CRL & ~(0xFu << 12)) | (0x4u << 12);

    TIM2->CR1 = 0u;
    TIM2->CR2 = 0u;
    TIM2->SMCR = 0u;
    TIM2->DIER = 0u;
    TIM2->CCER = 0u;
    divider = system_apb1_timer_clock_hz() / AUTOBAUD_TIMER_HZ;
    TIM2->PSC = (divider > 0u) ? (divider - 1u) : 0u;
    TIM2->ARR = 0xFFFFu;
    TIM2->CNT = 0u;
    TIM2->CCMR1 = 0u;
    TIM2->CCMR2 = (1u << 8); /* CH4 direct input TI4, rising edge. */
    TIM2->EGR = 1u;
    TIM2->SR = 0u;

    DMA1_CHANNEL7->CCR = 0u;
    DMA1->IFCR = DMA_CHANNEL7_FLAGS;
    DMA1_CHANNEL7->CPAR = (uint32_t)(uintptr_t)&TIM2->CCR4;
    DMA1_CHANNEL7->CMAR = (uint32_t)(uintptr_t)g_autobaud_edges;
    DMA1_CHANNEL7->CNDTR = AUTOBAUD_EDGE_COUNT;
    DMA1_CHANNEL7->CCR = (2u << 12) | (1u << 10) | (1u << 8) |
                         (1u << 7) | 1u;

    TIM2->DIER = TIM_DIER_CC4DE;
    TIM2->CCER = TIM_CCER_CC4E;
    TIM2->CR1 = 1u;
    g_autobaud_deadline_ms = now_ms + AUTOBAUD_TIMEOUT_MS;
    g_autobaud_status = UART_AUTOBAUD_DETECTING;
}

UartAutoBaudStatus_t bsp_uart2_autobaud_poll(
    uint32_t now_ms, UartAutoBaudResult_t *result)
{
    if (g_autobaud_status == UART_AUTOBAUD_DETECTING) {
        if (DMA1_CHANNEL7->CNDTR == 0u) {
            autobaud_release_capture();
            if (autobaud_analyze(&g_autobaud_result)) {
                bsp_uart2_set_baud(g_autobaud_result.baud_rate);
                g_autobaud_status = UART_AUTOBAUD_LOCKED;
            } else {
                bsp_uart2_set_baud(g_autobaud_previous_baud);
                g_autobaud_status = UART_AUTOBAUD_NO_MATCH;
            }
        } else if (deadline_reached(now_ms, g_autobaud_deadline_ms)) {
            autobaud_release_capture();
            bsp_uart2_set_baud(g_autobaud_previous_baud);
            g_autobaud_status = UART_AUTOBAUD_TIMEOUT;
        }
    }
    if (result != NULL) {
        *result = g_autobaud_result;
    }
    return g_autobaud_status;
}

void bsp_uart2_autobaud_cancel(void)
{
    if (g_autobaud_status == UART_AUTOBAUD_DETECTING) {
        autobaud_release_capture();
        bsp_uart2_set_baud(g_autobaud_previous_baud);
    }
    g_autobaud_status = UART_AUTOBAUD_IDLE;
}

void USART2_IRQHandler(void)
{
    const uint32_t status = USART2->SR;

    if ((status & (USART_SR_RXNE | USART_SR_ORE | USART_SR_NE |
                   USART_SR_FE | USART_SR_PE)) != 0u) {
        const uint8_t value = (uint8_t)USART2->DR;

        if ((status & (USART_SR_ORE | USART_SR_NE | USART_SR_FE |
                       USART_SR_PE)) != 0u) {
            ++g_error_count;
        }
        if ((status & USART_SR_RXNE) != 0u) {
            ++g_rx_count;
            if (!ringbuffer_write_isr(&g_uart2_rx_buffer, value)) {
                ++g_drop_count;
            }
        }
    }
    if (((status & USART_SR_TXE) != 0u) &&
        ((USART2->CR1 & USART_CR1_TXEIE) != 0u)) {
        uint8_t value;

        if (ringbuffer_read(&g_uart2_tx_buffer, &value)) {
            USART2->DR = value;
            ++g_tx_count;
        } else {
            USART2->CR1 &= ~USART_CR1_TXEIE;
        }
    }
}
