#ifndef BSP_ADC_H
#define BSP_ADC_H

#include <stdbool.h>
#include <stdint.h>

void bsp_adc_init(void);
void bsp_adc_voltmeter_start(void);
void bsp_adc_stop(void);
bool bsp_adc_voltmeter_update(uint32_t now_ms);
void bsp_adc_voltmeter_reset_range(void);
uint16_t bsp_adc_raw(void);
uint16_t bsp_adc_min_raw(void);
uint16_t bsp_adc_max_raw(void);
uint16_t bsp_adc_raw_to_mv(uint16_t raw);

#define SCOPE_BUFFER_SIZE 256u
#define SCOPE_DISPLAY_POINTS 128u

void bsp_scope_start(void);
void bsp_scope_stop(void);
bool bsp_scope_update(uint32_t now_ms);
const uint16_t *bsp_scope_display_buffer(void);
uint16_t bsp_scope_min_raw(void);
uint16_t bsp_scope_max_raw(void);
uint16_t bsp_scope_average_raw(void);

#endif
