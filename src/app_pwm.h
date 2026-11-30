#ifndef APP_PWM_H
#define APP_PWM_H

#include <stdbool.h>

#include "bsp_key.h"

typedef enum {
    APP_PWM_MODE_PWM = 0,
    APP_PWM_MODE_SERVO,
} AppPwmMode_t;

typedef enum {
    APP_PWM_KEY_IGNORED = 0,
    APP_PWM_KEY_HANDLED,
    APP_PWM_KEY_EXIT,
    APP_PWM_KEY_REQUEST_PWM_MODAL,
    APP_PWM_KEY_REQUEST_SERVO_MODAL,
} AppPwmKeyResult_t;

void app_pwm_enter(void);
void app_pwm_leave(void);
AppPwmKeyResult_t app_pwm_handle_key(KeyEvent_t event);
void app_pwm_confirm_mode(AppPwmMode_t mode);
void app_pwm_render(void);

#endif
