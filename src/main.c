#include <stdint.h>

#include "app.h"
#include "bsp_adc.h"
#include "bsp_key.h"
#include "bsp_led.h"
#include "debug_uart.h"
#include "debug_console.h"
#include "gui.h"
#include "log.h"
#include "system_clock.h"
#include "system_time.h"

int main(void)
{
    const bool clock_ok = system_clock_init();

    system_time_init();
    debug_uart_init();
    bsp_led_init();
    bsp_key_init();
    bsp_adc_init();
    (void)printf("\r\n[BOOT] System Start\r\n");
    LOG_INFO("Clock=%lu MHz%s", (unsigned long)(system_core_clock_hz() /
             1000000u), clock_ok ? "" : " HSE FALLBACK");
    LOG_INFO("USART1 115200 8N1");
    LOG_TAG("CONSOLE", "W/S/A/D/E/Q = UP/DOWN/LEFT/RIGHT/OK/BACK");
    if (!clock_ok) {
        bsp_led_set_error(true);
        LOG_ERROR("HSE/PLL startup failed; running from HSI");
    }

    GUI_Init();
    LOG_TAG("LCD", "U8g2 UC1701 SW SPI Init OK");
    app_init();

    for (;;) {
        const uint32_t now_ms = system_millis();

        bsp_key_update(now_ms);
        debug_console_update();
        bsp_led_update(now_ms);
        app_update(now_ms);
        app_render(now_ms);
        __asm volatile ("wfi");
    }
}
