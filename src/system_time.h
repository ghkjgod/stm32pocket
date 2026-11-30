#ifndef SYSTEM_TIME_H
#define SYSTEM_TIME_H

#include <stdint.h>

void system_time_init(void);
uint32_t system_millis(void);
void system_delay_ms(uint32_t milliseconds);

#endif
