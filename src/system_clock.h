#ifndef SYSTEM_CLOCK_H
#define SYSTEM_CLOCK_H

#include <stdbool.h>
#include <stdint.h>

bool system_clock_init(void);
uint32_t system_core_clock_hz(void);
uint32_t system_apb1_clock_hz(void);
uint32_t system_apb2_clock_hz(void);
uint32_t system_apb1_timer_clock_hz(void);

#endif
