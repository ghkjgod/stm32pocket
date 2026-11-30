#ifndef BSP_PWM_H
#define BSP_PWM_H

#include <stdbool.h>
#include <stdint.h>

void bsp_pwm_init(void);
void bsp_pwm_set(uint32_t frequency_hz, uint8_t duty_percent);
void bsp_servo_set_angle(uint16_t angle_degrees);
void bsp_pwm_start(void);
void bsp_pwm_stop(void);
bool bsp_pwm_is_running(void);
uint32_t bsp_pwm_frequency_hz(void);
uint32_t bsp_pwm_actual_frequency_hz(void);
uint8_t bsp_pwm_duty_percent(void);
uint16_t bsp_servo_angle_degrees(void);
uint16_t bsp_servo_pulse_us(void);

#endif
