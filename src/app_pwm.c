#include "app_pwm.h"

#include <stdint.h>

#include "bsp_pwm.h"
#include "gui.h"
#include "log.h"

static const uint16_t g_servo_angles[] = {
    0u, 30u, 60u, 90u, 120u, 150u, 180u,
};

static uint8_t g_selected;
static uint8_t g_servo_angle_index;
static AppPwmMode_t g_mode;

static uint32_t frequency_step(uint32_t frequency)
{
    if (frequency < 10u) {
        return 1u;
    }
    if (frequency < 100u) {
        return 10u;
    }
    if (frequency < 1000u) {
        return 100u;
    }
    if (frequency < 10000u) {
        return 1000u;
    }
    return 10000u;
}

static void change_pwm_value(int8_t direction)
{
    uint32_t frequency = bsp_pwm_frequency_hz();
    uint8_t duty = bsp_pwm_duty_percent();

    if (g_selected == 1u) {
        const uint32_t step = frequency_step(frequency);

        if (direction > 0) {
            frequency = (frequency > (100000u - step)) ?
                        100000u : frequency + step;
        } else {
            frequency = (frequency <= step) ? 1u : frequency - step;
        }
    } else if ((g_selected == 2u) && (direction > 0)) {
        if (duty < 99u) {
            ++duty;
        }
    } else if ((g_selected == 2u) && (duty > 1u)) {
        --duty;
    }
    bsp_pwm_set(frequency, duty);
}

static void change_servo_angle(int8_t direction)
{
    if ((direction < 0) && (g_servo_angle_index > 0u)) {
        --g_servo_angle_index;
    } else if ((direction > 0) &&
               (g_servo_angle_index + 1u <
                (sizeof(g_servo_angles) / sizeof(g_servo_angles[0])))) {
        ++g_servo_angle_index;
    } else {
        return;
    }
    bsp_servo_set_angle(g_servo_angles[g_servo_angle_index]);
}

void app_pwm_enter(void)
{
    g_selected = 0u;
    g_servo_angle_index = 3u;
    g_mode = APP_PWM_MODE_PWM;
    bsp_pwm_init();
    LOG_INFO("PWM generator ready");
}

void app_pwm_leave(void) { bsp_pwm_stop(); }

void app_pwm_confirm_mode(AppPwmMode_t mode)
{
    bsp_pwm_stop();
    g_mode = mode;
    g_selected = 0u;
    if (g_mode == APP_PWM_MODE_SERVO) {
        bsp_servo_set_angle(g_servo_angles[g_servo_angle_index]);
        LOG_INFO("Servo ready Angle=%u Pulse=%u us",
                 bsp_servo_angle_degrees(), bsp_servo_pulse_us());
    } else {
        bsp_pwm_set(bsp_pwm_frequency_hz(), bsp_pwm_duty_percent());
        LOG_INFO("PWM ready F=%lu Hz Duty=%u%%",
                 (unsigned long)bsp_pwm_actual_frequency_hz(),
                 bsp_pwm_duty_percent());
    }
}

AppPwmKeyResult_t app_pwm_handle_key(KeyEvent_t event)
{
    const uint8_t last_row =
        (g_mode == APP_PWM_MODE_SERVO) ? 1u : 2u;

    if ((event == KEY_EVENT_UP) && (g_selected > 0u)) {
        --g_selected;
    } else if ((event == KEY_EVENT_DOWN) && (g_selected < last_row)) {
        ++g_selected;
    } else if ((event == KEY_EVENT_LEFT) || (event == KEY_EVENT_RIGHT)) {
        if (g_selected == 0u) {
            bsp_pwm_stop();
            return (g_mode == APP_PWM_MODE_PWM) ?
                   APP_PWM_KEY_REQUEST_SERVO_MODAL :
                   APP_PWM_KEY_REQUEST_PWM_MODAL;
        }
        if (g_mode == APP_PWM_MODE_SERVO) {
            change_servo_angle((event == KEY_EVENT_RIGHT) ? 1 : -1);
        } else {
            change_pwm_value((event == KEY_EVENT_RIGHT) ? 1 : -1);
        }
    } else if (event == KEY_EVENT_OK) {
        if (bsp_pwm_is_running()) {
            bsp_pwm_stop();
            LOG_INFO("%s stopped",
                     (g_mode == APP_PWM_MODE_SERVO) ? "Servo" : "PWM");
        } else {
            bsp_pwm_start();
            if (g_mode == APP_PWM_MODE_SERVO) {
                LOG_INFO("Servo started Angle=%u Pulse=%u us",
                         bsp_servo_angle_degrees(), bsp_servo_pulse_us());
            } else {
                LOG_INFO("PWM started F=%lu Hz Duty=%u%%",
                         (unsigned long)bsp_pwm_actual_frequency_hz(),
                         bsp_pwm_duty_percent());
            }
        }
    } else if (event == KEY_EVENT_BACK) {
        bsp_pwm_stop();
        return APP_PWM_KEY_EXIT;
    } else {
        return APP_PWM_KEY_IGNORED;
    }
    return APP_PWM_KEY_HANDLED;
}

void app_pwm_render(void)
{
    GUI_DrawString(28u, 0u,
                   (g_mode == APP_PWM_MODE_SERVO) ?
                   "SERVO OUTPUT" : "PWM OUTPUT");
    GUI_DrawLine(0, 9, 127, 9, true);
    GUI_DrawString(0u, 13u, (g_selected == 0u) ? ">MODE:" : " MODE:");
    GUI_DrawString(42u, 13u,
                   (g_mode == APP_PWM_MODE_SERVO) ? "SERVO" : "PWM");

    if (g_mode == APP_PWM_MODE_SERVO) {
        GUI_DrawString(0u, 24u, (g_selected == 1u) ? ">ANGLE:" : " ANGLE:");
        GUI_DrawNumber(48u, 24u, bsp_servo_angle_degrees());
        GUI_DrawString(72u, 24u, "DEG");
        GUI_DrawString(0u, 35u, " PULSE:");
        GUI_DrawNumber(48u, 35u, bsp_servo_pulse_us());
        GUI_DrawString(84u, 35u, "US");
    } else {
        GUI_DrawString(0u, 24u, (g_selected == 1u) ? ">FREQ:" : " FREQ:");
        GUI_DrawNumber(42u, 24u, (int32_t)bsp_pwm_frequency_hz());
        GUI_DrawString(102u, 24u, "HZ");
        GUI_DrawString(0u, 35u, (g_selected == 2u) ? ">DUTY:" : " DUTY:");
        GUI_DrawNumber(42u, 35u, bsp_pwm_duty_percent());
        GUI_DrawString(60u, 35u, "%");
    }
    GUI_DrawString(34u, 45u,
                   bsp_pwm_is_running() ? "[ RUNNING ]" : "[ STOPPED ]");
    GUI_DrawString(0u, 55u, "OK:RUN MODE:<>");
}
