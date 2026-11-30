#ifndef BSP_FREQ_H
#define BSP_FREQ_H

#include <stdint.h>

typedef enum {
    FREQ_STATUS_NO_SIGNAL = 0,
    FREQ_STATUS_VALID,
    FREQ_STATUS_TOO_LOW,
    FREQ_STATUS_TOO_HIGH,
} FreqStatus_t;

void bsp_freq_start(void);
void bsp_freq_stop(void);
void bsp_freq_update(uint32_t now_ms);
FreqStatus_t bsp_freq_status(void);
uint32_t bsp_freq_millihz(void);
uint32_t bsp_freq_period_us(void);
uint16_t bsp_freq_duty_permille(void);

#endif
