#include "bsp_led.h"

#include "stm32f103.h"
#include "system_time.h"

#define STATUS_LED_PIN                13u
#define HEARTBEAT_OFF_TIME_MS         950u
#define HEARTBEAT_ON_TIME_MS          50u
#define ACTIVITY_PULSE_TIME_MS        50u
#define ERROR_TOGGLE_TIME_MS          125u

static bool g_heartbeat_on;
static uint32_t g_heartbeat_deadline;
static bool g_activity_active;
static uint32_t g_activity_deadline;
static bool g_error_active;
static bool g_error_led_on;
static uint32_t g_error_deadline;
static bool g_output_on;

static bool deadline_reached(uint32_t now_ms, uint32_t deadline_ms)
{
    return (int32_t)(now_ms - deadline_ms) >= 0;
}

static void set_led_output(bool on)
{
    if (on == g_output_on) {
        return;
    }

    /* The Blue Pill PC13 LED is active low. */
    GPIOC->BSRR = on ? GPIO_PIN_RESET(STATUS_LED_PIN) :
                       GPIO_PIN_SET(STATUS_LED_PIN);
    g_output_on = on;
}

void bsp_led_init(void)
{
    const uint32_t now_ms = system_millis();

    RCC->APB2ENR |= RCC_APB2ENR_IOPCEN;
    GPIOC->BSRR = GPIO_PIN_SET(STATUS_LED_PIN);
    GPIOC->CRH = (GPIOC->CRH & ~(0xFu << 20)) | (0x2u << 20);

    g_heartbeat_on = false;
    g_heartbeat_deadline = now_ms + HEARTBEAT_OFF_TIME_MS;
    g_activity_active = false;
    g_activity_deadline = now_ms;
    g_error_active = false;
    g_error_led_on = false;
    g_error_deadline = now_ms;
    g_output_on = false;
}

void bsp_led_update(uint32_t now_ms)
{
    bool requested_on;

    if (g_error_active) {
        if (deadline_reached(now_ms, g_error_deadline)) {
            g_error_led_on = !g_error_led_on;
            g_error_deadline = now_ms + ERROR_TOGGLE_TIME_MS;
        }
        set_led_output(g_error_led_on);
        return;
    }

    if (deadline_reached(now_ms, g_heartbeat_deadline)) {
        g_heartbeat_on = !g_heartbeat_on;
        g_heartbeat_deadline = now_ms +
            (g_heartbeat_on ? HEARTBEAT_ON_TIME_MS : HEARTBEAT_OFF_TIME_MS);
    }
    if (g_activity_active && deadline_reached(now_ms, g_activity_deadline)) {
        g_activity_active = false;
    }

    requested_on = g_heartbeat_on || g_activity_active;
    set_led_output(requested_on);
}

void bsp_led_notify_activity(void)
{
    g_activity_active = true;
    g_activity_deadline = system_millis() + ACTIVITY_PULSE_TIME_MS;
}

void bsp_led_set_error(bool active)
{
    const uint32_t now_ms = system_millis();

    if (active == g_error_active) {
        return;
    }
    g_error_active = active;
    g_error_led_on = false;
    g_error_deadline = now_ms;
    if (!active) {
        g_heartbeat_on = false;
        g_heartbeat_deadline = now_ms + HEARTBEAT_OFF_TIME_MS;
    }
}
