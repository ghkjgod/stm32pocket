#include "bsp_key.h"

#include <stdbool.h>
#include <stddef.h>

#include "stm32f103.h"
#include "system_time.h"

#define KEY_SCAN_INTERVAL_MS  5u
#define KEY_DEBOUNCE_TIME_MS  15u
#define KEY_EVENT_QUEUE_SIZE  8u

typedef struct {
    uint8_t pin;
    KeyEvent_t event;
} key_definition_type;

typedef struct {
    bool stable_pressed;
    bool candidate_pressed;
    uint32_t candidate_since_ms;
} key_state_type;

static const key_definition_type g_key_definitions[] = {
    {12u, KEY_EVENT_UP},
    {13u, KEY_EVENT_DOWN},
    {8u, KEY_EVENT_LEFT},
    {9u, KEY_EVENT_RIGHT},
    {14u, KEY_EVENT_OK},
    {15u, KEY_EVENT_BACK},
};

static key_state_type g_key_states[
    sizeof(g_key_definitions) / sizeof(g_key_definitions[0])];
static KeyEvent_t g_event_queue[KEY_EVENT_QUEUE_SIZE];
static uint8_t g_queue_read_index;
static uint8_t g_queue_write_index;
static uint8_t g_queue_count;
static uint32_t g_next_scan_ms;

static bool deadline_reached(uint32_t now_ms, uint32_t deadline_ms)
{
    return (int32_t)(now_ms - deadline_ms) >= 0;
}

static bool key_is_pressed(uint8_t pin)
{
    return (GPIOB->IDR & (1u << pin)) == 0u;
}

static void queue_event(KeyEvent_t event)
{
    if (g_queue_count >= KEY_EVENT_QUEUE_SIZE) {
        return;
    }
    g_event_queue[g_queue_write_index] = event;
    g_queue_write_index = (uint8_t)((g_queue_write_index + 1u) %
                                    KEY_EVENT_QUEUE_SIZE);
    ++g_queue_count;
}

void bsp_key_init(void)
{
    static const uint8_t key_pins[] = {8u, 9u, 12u, 13u, 14u, 15u};
    const uint32_t now_ms = system_millis();
    uint32_t configuration_mask = 0u;
    uint32_t configuration_value = 0u;
    uint32_t pullup_mask = 0u;
    size_t index;

    RCC->APB2ENR |= RCC_APB2ENR_IOPBEN;
    for (index = 0u; index < (sizeof(key_pins) / sizeof(key_pins[0])); ++index) {
        const uint32_t shift = (uint32_t)(key_pins[index] - 8u) * 4u;

        configuration_mask |= 0xFu << shift;
        configuration_value |= 0x8u << shift;
        pullup_mask |= 1u << key_pins[index];
    }
    GPIOB->BSRR = pullup_mask;
    GPIOB->CRH = (GPIOB->CRH & ~configuration_mask) | configuration_value;

    g_queue_read_index = 0u;
    g_queue_write_index = 0u;
    g_queue_count = 0u;
    g_next_scan_ms = now_ms;
    for (index = 0u;
         index < (sizeof(g_key_definitions) / sizeof(g_key_definitions[0]));
         ++index) {
        const bool pressed = key_is_pressed(g_key_definitions[index].pin);

        g_key_states[index].stable_pressed = pressed;
        g_key_states[index].candidate_pressed = pressed;
        g_key_states[index].candidate_since_ms = now_ms;
    }
}

void bsp_key_update(uint32_t now_ms)
{
    size_t index;

    if (!deadline_reached(now_ms, g_next_scan_ms)) {
        return;
    }
    g_next_scan_ms = now_ms + KEY_SCAN_INTERVAL_MS;

    for (index = 0u;
         index < (sizeof(g_key_definitions) / sizeof(g_key_definitions[0]));
         ++index) {
        key_state_type *const state = &g_key_states[index];
        const bool pressed = key_is_pressed(g_key_definitions[index].pin);

        if (pressed != state->candidate_pressed) {
            state->candidate_pressed = pressed;
            state->candidate_since_ms = now_ms;
        } else if ((pressed != state->stable_pressed) &&
                   ((uint32_t)(now_ms - state->candidate_since_ms) >=
                    KEY_DEBOUNCE_TIME_MS)) {
            state->stable_pressed = pressed;
            if (pressed) {
                queue_event(g_key_definitions[index].event);
            }
        }
    }
}

KeyEvent_t Key_GetEvent(void)
{
    KeyEvent_t event;

    if (g_queue_count == 0u) {
        return KEY_EVENT_NONE;
    }
    event = g_event_queue[g_queue_read_index];
    g_queue_read_index = (uint8_t)((g_queue_read_index + 1u) %
                                   KEY_EVENT_QUEUE_SIZE);
    --g_queue_count;
    return event;
}

void bsp_key_inject(KeyEvent_t event)
{
    if ((event > KEY_EVENT_NONE) && (event <= KEY_EVENT_BACK)) {
        queue_event(event);
    }
}

const char *bsp_key_event_name(KeyEvent_t event)
{
    switch (event) {
    case KEY_EVENT_UP:
        return "UP";
    case KEY_EVENT_DOWN:
        return "DOWN";
    case KEY_EVENT_LEFT:
        return "LEFT";
    case KEY_EVENT_RIGHT:
        return "RIGHT";
    case KEY_EVENT_OK:
        return "OK";
    case KEY_EVENT_BACK:
        return "BACK";
    case KEY_EVENT_NONE:
    default:
        return "NONE";
    }
}
