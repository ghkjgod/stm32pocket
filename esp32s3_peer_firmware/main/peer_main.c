#include <ctype.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "driver/gpio.h"
#include "driver/gptimer.h"
#include "driver/ledc.h"
#include "driver/mcpwm_cap.h"
#include "driver/uart.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define PEER_VERSION "1.0.0"

/* Keep every external pin assignment in one place. */
enum {
    PEER_UART_PORT = UART_NUM_1,
    PEER_UART_TX_GPIO = GPIO_NUM_1,
    PEER_UART_RX_GPIO = GPIO_NUM_2,
    FREQUENCY_OUT_GPIO = GPIO_NUM_40,
    SCOPE_OUT_GPIO = GPIO_NUM_21,
    PWM_CAPTURE_GPIO = GPIO_NUM_42,
};

#define UART_RX_BUFFER_SIZE 4096
#define UART_TX_BUFFER_SIZE 4096
#define COMMAND_LINE_SIZE 256
#define AT_LINE_SIZE 128
#define WAVE_TIMER_RESOLUTION_HZ 10000000U
#define APB_CLOCK_HZ 80000000U
#define CAPTURE_NO_SIGNAL_MS 3000U

typedef enum {
    STREAM_OFF,
    STREAM_ASCII,
    STREAM_HEX,
    STREAM_BINARY,
    STREAM_COUNT,
    STREAM_BURST,
    STREAM_TRAIN,
} stream_mode_t;

typedef struct {
    gpio_num_t gpio;
    ledc_timer_t ledc_timer;
    ledc_channel_t ledc_channel;
    gptimer_handle_t slow_timer;
    volatile uint32_t high_ticks;
    volatile uint32_t low_ticks;
    volatile bool level;
    bool slow_running;
    bool ledc_running;
    bool enabled;
    uint32_t frequency_hz;
    uint32_t duty_percent;
} wave_output_t;

typedef struct {
    volatile uint32_t prior_rise;
    volatile uint32_t latest_rise;
    volatile uint32_t latest_fall;
    volatile uint32_t period_ticks;
    volatile uint32_t high_ticks;
    volatile TickType_t update_tick;
    volatile uint32_t samples;
} capture_state_t;

static const char *TAG = "stm32_peer";
static portMUX_TYPE s_capture_lock = portMUX_INITIALIZER_UNLOCKED;
static capture_state_t s_capture;
static uint32_t s_capture_resolution_hz;
static bool s_capture_auto_report = true;
static uint8_t s_capture_positive_tag;
static uint8_t s_capture_negative_tag;
static uint32_t s_peer_baud = 115200;
static volatile stream_mode_t s_stream_mode = STREAM_OFF;
static volatile uint32_t s_stream_interval_ms = 1000;
static volatile uint32_t s_stream_burst_bytes = 1024;
static uint8_t s_sequence;

static wave_output_t s_frequency_output = {
    .gpio = FREQUENCY_OUT_GPIO,
    .ledc_timer = LEDC_TIMER_0,
    .ledc_channel = LEDC_CHANNEL_0,
};
static wave_output_t s_scope_output = {
    .gpio = SCOPE_OUT_GPIO,
    .ledc_timer = LEDC_TIMER_1,
    .ledc_channel = LEDC_CHANNEL_1,
};

static bool baud_is_supported(uint32_t baud)
{
    static const uint32_t rates[] = {
        1200, 2400, 4800, 9600, 19200, 38400, 57600,
        115200, 230400, 460800, 921600,
    };
    for (size_t i = 0; i < sizeof(rates) / sizeof(rates[0]); ++i) {
        if (baud == rates[i]) {
            return true;
        }
    }
    return false;
}

static bool IRAM_ATTR wave_alarm_callback(gptimer_handle_t timer,
                                           const gptimer_alarm_event_data_t *event,
                                           void *user_data)
{
    wave_output_t *output = (wave_output_t *)user_data;
    output->level = !output->level;
    gpio_set_level(output->gpio, output->level ? 1 : 0);
    uint32_t interval = output->level ? output->high_ticks : output->low_ticks;
    gptimer_alarm_config_t alarm = {
        .alarm_count = event->alarm_value + interval,
    };
    gptimer_set_alarm_action(timer, &alarm);
    return false;
}

static void wave_output_init(wave_output_t *output)
{
    gpio_config_t io_config = {
        .pin_bit_mask = 1ULL << output->gpio,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_ENABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&io_config));
    ESP_ERROR_CHECK(gpio_set_level(output->gpio, 0));

    gptimer_config_t timer_config = {
        .clk_src = GPTIMER_CLK_SRC_DEFAULT,
        .direction = GPTIMER_COUNT_UP,
        .resolution_hz = WAVE_TIMER_RESOLUTION_HZ,
    };
    ESP_ERROR_CHECK(gptimer_new_timer(&timer_config, &output->slow_timer));
    gptimer_event_callbacks_t callbacks = {
        .on_alarm = wave_alarm_callback,
    };
    ESP_ERROR_CHECK(gptimer_register_event_callbacks(output->slow_timer, &callbacks, output));
    ESP_ERROR_CHECK(gptimer_enable(output->slow_timer));
}

static void wave_output_stop(wave_output_t *output)
{
    if (output->slow_running) {
        ESP_ERROR_CHECK(gptimer_stop(output->slow_timer));
        output->slow_running = false;
    }
    if (output->ledc_running) {
        ESP_ERROR_CHECK(ledc_stop(LEDC_LOW_SPEED_MODE, output->ledc_channel, 0));
        output->ledc_running = false;
    }
    ESP_ERROR_CHECK(gpio_reset_pin(output->gpio));
    ESP_ERROR_CHECK(gpio_set_direction(output->gpio, GPIO_MODE_OUTPUT));
    ESP_ERROR_CHECK(gpio_set_level(output->gpio, 0));
    output->level = false;
    output->enabled = false;
}

static esp_err_t wave_output_set(wave_output_t *output, uint32_t frequency_hz,
                                 uint32_t duty_percent)
{
    if (frequency_hz < 1 || frequency_hz > 100000 || duty_percent < 1 || duty_percent > 99) {
        return ESP_ERR_INVALID_ARG;
    }

    wave_output_stop(output);
    output->frequency_hz = frequency_hz;
    output->duty_percent = duty_percent;

    if (frequency_hz < 5) {
        const uint32_t period_ticks = WAVE_TIMER_RESOLUTION_HZ / frequency_hz;
        output->high_ticks = (uint32_t)(((uint64_t)period_ticks * duty_percent) / 100U);
        output->low_ticks = period_ticks - output->high_ticks;
        if (output->high_ticks == 0) {
            output->high_ticks = 1;
        }
        if (output->low_ticks == 0) {
            output->low_ticks = 1;
        }
        output->level = false;
        ESP_ERROR_CHECK(gptimer_set_raw_count(output->slow_timer, 0));
        gptimer_alarm_config_t alarm = {
            .alarm_count = 1,
        };
        ESP_ERROR_CHECK(gptimer_set_alarm_action(output->slow_timer, &alarm));
        ESP_ERROR_CHECK(gptimer_start(output->slow_timer));
        output->slow_running = true;
    } else {
        uint32_t resolution = ledc_find_suitable_duty_resolution(APB_CLOCK_HZ, frequency_hz);
        if (resolution == 0) {
            return ESP_ERR_NOT_SUPPORTED;
        }
        if (resolution >= LEDC_TIMER_BIT_MAX) {
            resolution = LEDC_TIMER_BIT_MAX - 1U;
        }
        ledc_timer_config_t timer_config = {
            .speed_mode = LEDC_LOW_SPEED_MODE,
            .duty_resolution = (ledc_timer_bit_t)resolution,
            .timer_num = output->ledc_timer,
            .freq_hz = frequency_hz,
            .clk_cfg = LEDC_AUTO_CLK,
        };
        ESP_RETURN_ON_ERROR(ledc_timer_config(&timer_config), TAG, "LEDC timer configuration failed");

        uint32_t duty_steps = 1U << resolution;
        uint32_t duty = (uint32_t)(((uint64_t)duty_steps * duty_percent) / 100U);
        if (duty >= duty_steps) {
            duty = duty_steps - 1U;
        }
        ledc_channel_config_t channel_config = {
            .gpio_num = output->gpio,
            .speed_mode = LEDC_LOW_SPEED_MODE,
            .channel = output->ledc_channel,
            .intr_type = LEDC_INTR_DISABLE,
            .timer_sel = output->ledc_timer,
            .duty = duty,
            .hpoint = 0,
        };
        ESP_RETURN_ON_ERROR(ledc_channel_config(&channel_config), TAG, "LEDC channel configuration failed");
        output->ledc_running = true;
    }

    output->enabled = true;
    return ESP_OK;
}

static bool IRAM_ATTR capture_callback(mcpwm_cap_channel_handle_t channel,
                                       const mcpwm_capture_event_data_t *event,
                                       void *user_data)
{
    (void)channel;
    portENTER_CRITICAL_ISR(&s_capture_lock);
    if (user_data == &s_capture_positive_tag) {
        if (s_capture.latest_rise != 0) {
            s_capture.period_ticks = event->cap_value - s_capture.latest_rise;
            s_capture.prior_rise = s_capture.latest_rise;
            s_capture.samples++;
        }
        s_capture.latest_rise = event->cap_value;
    } else {
        s_capture.latest_fall = event->cap_value;
    }

    /* Separate hardware channels can deliver close edges out of callback
     * order. Pair by capture timestamps, accepting only a width shorter than
     * one measured period. This covers both very narrow and very wide pulses. */
    if ((s_capture.latest_fall != 0) && (s_capture.period_ticks != 0)) {
        uint32_t width = s_capture.latest_fall - s_capture.latest_rise;
        if (width < s_capture.period_ticks) {
            s_capture.high_ticks = width;
        } else if (s_capture.prior_rise != 0) {
            width = s_capture.latest_fall - s_capture.prior_rise;
            if (width < s_capture.period_ticks) {
                s_capture.high_ticks = width;
            }
        }
    }
    s_capture.update_tick = xTaskGetTickCountFromISR();
    portEXIT_CRITICAL_ISR(&s_capture_lock);
    return false;
}

static void capture_init(void)
{
    mcpwm_cap_timer_handle_t timer = NULL;
    mcpwm_capture_timer_config_t timer_config = {
        .clk_src = MCPWM_CAPTURE_CLK_SRC_DEFAULT,
        .group_id = 0,
    };
    ESP_ERROR_CHECK(mcpwm_new_capture_timer(&timer_config, &timer));
    ESP_ERROR_CHECK(mcpwm_capture_timer_get_resolution(timer, &s_capture_resolution_hz));

    mcpwm_cap_channel_handle_t positive_channel = NULL;
    mcpwm_capture_channel_config_t positive_config = {
        .gpio_num = PWM_CAPTURE_GPIO,
        .prescale = 1,
        .flags.pos_edge = true,
        .flags.neg_edge = false,
    };
    ESP_ERROR_CHECK(mcpwm_new_capture_channel(timer, &positive_config,
                                               &positive_channel));
    mcpwm_cap_channel_handle_t negative_channel = NULL;
    mcpwm_capture_channel_config_t negative_config = {
        .gpio_num = PWM_CAPTURE_GPIO,
        .prescale = 1,
        .flags.pos_edge = false,
        .flags.neg_edge = true,
    };
    ESP_ERROR_CHECK(mcpwm_new_capture_channel(timer, &negative_config,
                                               &negative_channel));
    ESP_ERROR_CHECK(gpio_set_pull_mode(PWM_CAPTURE_GPIO, GPIO_PULLDOWN_ONLY));
    mcpwm_capture_event_callbacks_t callbacks = {
        .on_cap = capture_callback,
    };
    ESP_ERROR_CHECK(mcpwm_capture_channel_register_event_callbacks(
        positive_channel, &callbacks, &s_capture_positive_tag));
    ESP_ERROR_CHECK(mcpwm_capture_channel_register_event_callbacks(
        negative_channel, &callbacks, &s_capture_negative_tag));
    ESP_ERROR_CHECK(mcpwm_capture_channel_enable(positive_channel));
    ESP_ERROR_CHECK(mcpwm_capture_channel_enable(negative_channel));
    ESP_ERROR_CHECK(mcpwm_capture_timer_enable(timer));
    ESP_ERROR_CHECK(mcpwm_capture_timer_start(timer));
}

static void capture_report(void)
{
    uint32_t period_ticks;
    uint32_t high_ticks;
    uint32_t samples;
    TickType_t update_tick;
    portENTER_CRITICAL(&s_capture_lock);
    period_ticks = s_capture.period_ticks;
    high_ticks = s_capture.high_ticks;
    samples = s_capture.samples;
    update_tick = s_capture.update_tick;
    portEXIT_CRITICAL(&s_capture_lock);

    TickType_t age = xTaskGetTickCount() - update_tick;
    if (period_ticks == 0 || age > pdMS_TO_TICKS(CAPTURE_NO_SIGNAL_MS)) {
        ESP_LOGI(TAG, "CAP GPIO42: NO SIGNAL");
        return;
    }

    double period_us = ((double)period_ticks * 1000000.0) / s_capture_resolution_hz;
    double high_us = ((double)high_ticks * 1000000.0) / s_capture_resolution_hz;
    double frequency_hz = s_capture_resolution_hz / (double)period_ticks;
    double duty = period_ticks == 0 ? 0.0 : (100.0 * high_ticks) / period_ticks;
    ESP_LOGI(TAG,
             "CAP GPIO42: freq=%.3f Hz period=%.3f us high=%.3f us duty=%.3f%% samples=%" PRIu32,
             frequency_hz, period_us, high_us, duty, samples);
}

static void peer_uart_write(const void *data, size_t length)
{
    if (length != 0) {
        uart_write_bytes(PEER_UART_PORT, data, length);
    }
}

static void peer_uart_write_text(const char *text)
{
    peer_uart_write(text, strlen(text));
}

static void send_count_sequence(uint32_t length)
{
    uint8_t block[256];
    while (length > 0) {
        size_t count = length > sizeof(block) ? sizeof(block) : length;
        for (size_t i = 0; i < count; ++i) {
            block[i] = s_sequence++;
        }
        peer_uart_write(block, count);
        length -= (uint32_t)count;
    }
}

static void send_training_frame(void)
{
    uint8_t training[32];
    memset(training, 0x55, sizeof(training));
    peer_uart_write(training, sizeof(training));
    uart_wait_tx_done(PEER_UART_PORT, pdMS_TO_TICKS(200));
    vTaskDelay(pdMS_TO_TICKS(30));
    peer_uart_write_text("AT\r\n");
}

static void send_stream_sample(stream_mode_t mode)
{
    static const uint8_t binary_frame[] = {
        0x00, 0x01, 0x02, 0x09, 0x0A, 0x0D, 0x1B, 0x20,
        0x55, 0x7E, 0x7F, 0x80, 0xA5, 0xFE, 0xFF,
    };
    switch (mode) {
        case STREAM_ASCII:
            peer_uart_write_text("ESP32-S3 peer ASCII: Hello STM32!\r\n");
            break;
        case STREAM_HEX:
        case STREAM_BINARY:
            peer_uart_write(binary_frame, sizeof(binary_frame));
            break;
        case STREAM_COUNT:
            send_count_sequence(256);
            break;
        case STREAM_BURST:
            send_count_sequence(s_stream_burst_bytes);
            break;
        case STREAM_TRAIN:
            send_training_frame();
            break;
        case STREAM_OFF:
        default:
            break;
    }
}

static void stream_task(void *argument)
{
    (void)argument;
    while (true) {
        stream_mode_t mode = s_stream_mode;
        uint32_t interval = s_stream_interval_ms;
        if (mode == STREAM_OFF) {
            vTaskDelay(pdMS_TO_TICKS(50));
            continue;
        }
        send_stream_sample(mode);
        vTaskDelay(pdMS_TO_TICKS(interval < 10 ? 10 : interval));
    }
}

static void at_reply_info(bool include_model, bool include_version)
{
    char response[192];
    int64_t uptime_ms = esp_timer_get_time() / 1000;
    int length = snprintf(response, sizeof(response),
                          "%s%sBAUD=%" PRIu32 "\r\nUPTIME_MS=%" PRIi64 "\r\nOK\r\n",
                          include_model ? "MODEL=ESP32-S3-STM32-PEER\r\n" : "",
                          include_version ? "VERSION=" PEER_VERSION "\r\n" : "",
                          s_peer_baud, uptime_ms);
    peer_uart_write(response, (size_t)length);
}

static void handle_at_command(const char *command)
{
    ESP_LOGI(TAG, "UART1 RX command: %s", command);
    if (strcmp(command, "AT") == 0) {
        peer_uart_write_text("OK\r\n");
    } else if (strcmp(command, "ATI") == 0 || strcmp(command, "AT+INFO") == 0) {
        at_reply_info(true, true);
    } else if (strcmp(command, "AT+GMR") == 0) {
        peer_uart_write_text("VERSION=" PEER_VERSION "\r\nOK\r\n");
    } else if (strcmp(command, "AT+BAUD?") == 0) {
        char response[48];
        int length = snprintf(response, sizeof(response), "BAUD=%" PRIu32 "\r\nOK\r\n", s_peer_baud);
        peer_uart_write(response, (size_t)length);
    } else if (strncmp(command, "AT+BAUD=", 8) == 0) {
        char *end = NULL;
        unsigned long requested = strtoul(command + 8, &end, 10);
        if (*end != '\0' || !baud_is_supported((uint32_t)requested)) {
            peer_uart_write_text("ERROR\r\n");
            return;
        }
        peer_uart_write_text("OK\r\n");
        uart_wait_tx_done(PEER_UART_PORT, pdMS_TO_TICKS(500));
        vTaskDelay(pdMS_TO_TICKS(50));
        ESP_ERROR_CHECK(uart_set_baudrate(PEER_UART_PORT, (uint32_t)requested));
        s_peer_baud = (uint32_t)requested;
        ESP_LOGI(TAG, "UART1 switched to %" PRIu32 " baud", s_peer_baud);
    } else {
        peer_uart_write_text("ERROR\r\n");
    }
}

static void uart1_rx_task(void *argument)
{
    (void)argument;
    uint8_t bytes[128];
    char line[AT_LINE_SIZE];
    size_t used = 0;
    while (true) {
        int received = uart_read_bytes(PEER_UART_PORT, bytes, sizeof(bytes), pdMS_TO_TICKS(20));
        for (int i = 0; i < received; ++i) {
            uint8_t value = bytes[i];
            if (value == '\r' || value == '\n') {
                if (used != 0) {
                    line[used] = '\0';
                    handle_at_command(line);
                    used = 0;
                }
            } else if (isprint(value)) {
                if (used + 1 < sizeof(line)) {
                    line[used++] = (char)value;
                } else {
                    used = 0;
                    peer_uart_write_text("ERROR\r\n");
                }
            } else {
                used = 0;
            }
        }
    }
}

static void print_help(void)
{
    printf("Commands:\r\n"
           "  help | status | pins\r\n"
           "  baud <1200..921600 common rate>\r\n"
           "  send ascii <text> | send hex <bytes> | send binary\r\n"
           "  send count <n> | send burst <n> | send train\r\n"
           "  stream off|ascii|hex|binary|count [interval_ms]\r\n"
           "  stream burst <bytes> [interval_ms] | train [interval_ms]\r\n"
           "  freq off | freq <1..100000 Hz> <1..99 duty>\r\n"
           "  scope off | scope <1..100000 Hz> <1..99 duty>\r\n"
           "  capture on|off|report\r\n");
}

static void print_status(void)
{
    printf("STATUS version=%s uart1=%" PRIu32 " stream=%d interval=%" PRIu32
           " freq=%s:%" PRIu32 ":%" PRIu32 " scope=%s:%" PRIu32 ":%" PRIu32 " capture=%s\r\n",
           PEER_VERSION, s_peer_baud, (int)s_stream_mode, s_stream_interval_ms,
           s_frequency_output.enabled ? "on" : "off", s_frequency_output.frequency_hz,
           s_frequency_output.duty_percent, s_scope_output.enabled ? "on" : "off",
           s_scope_output.frequency_hz, s_scope_output.duty_percent,
           s_capture_auto_report ? "on" : "off");
}

static bool parse_u32(const char *text, uint32_t *value)
{
    if (text == NULL || *text == '\0') {
        return false;
    }
    char *end = NULL;
    unsigned long parsed = strtoul(text, &end, 10);
    if (*end != '\0' || parsed > UINT32_MAX) {
        return false;
    }
    *value = (uint32_t)parsed;
    return true;
}

static void send_hex_text(const char *text)
{
    uint8_t bytes[128];
    size_t count = 0;
    while (*text != '\0' && count < sizeof(bytes)) {
        while (*text == ' ' || *text == ',' || *text == ':') {
            ++text;
        }
        if (*text == '\0') {
            break;
        }
        char *end = NULL;
        unsigned long value = strtoul(text, &end, 16);
        if (end == text || value > 0xFF) {
            printf("ERR invalid hex near '%s'\r\n", text);
            return;
        }
        bytes[count++] = (uint8_t)value;
        text = end;
    }
    peer_uart_write(bytes, count);
    printf("OK sent %u hex bytes\r\n", (unsigned)count);
}

static void configure_named_wave(const char *name, wave_output_t *output, char *arguments)
{
    char *save = NULL;
    char *frequency_text = strtok_r(arguments, " ", &save);
    if (frequency_text != NULL && strcmp(frequency_text, "off") == 0) {
        wave_output_stop(output);
        printf("OK %s GPIO%d off\r\n", name, output->gpio);
        return;
    }
    char *duty_text = strtok_r(NULL, " ", &save);
    uint32_t frequency;
    uint32_t duty;
    if (!parse_u32(frequency_text, &frequency) || !parse_u32(duty_text, &duty) ||
        wave_output_set(output, frequency, duty) != ESP_OK) {
        printf("ERR usage: %s off | %s <1..100000 Hz> <1..99 duty>\r\n", name, name);
        return;
    }
    printf("OK %s GPIO%d frequency=%" PRIu32 "Hz duty=%" PRIu32 "%%\r\n",
           name, output->gpio, frequency, duty);
}

static void handle_control_command(char *line)
{
    while (*line == ' ') {
        ++line;
    }
    size_t length = strlen(line);
    while (length > 0 && (line[length - 1] == '\r' || line[length - 1] == '\n' || line[length - 1] == ' ')) {
        line[--length] = '\0';
    }
    if (length == 0) {
        return;
    }

    if (strcmp(line, "help") == 0 || strcmp(line, "?") == 0) {
        print_help();
    } else if (strcmp(line, "status") == 0) {
        print_status();
    } else if (strcmp(line, "pins") == 0) {
        printf("PINS UART1 TX=GPIO%d RX=GPIO%d FREQ_OUT=GPIO%d SCOPE_OUT=GPIO%d PWM_CAPTURE=GPIO%d\r\n",
               PEER_UART_TX_GPIO, PEER_UART_RX_GPIO, FREQUENCY_OUT_GPIO,
               SCOPE_OUT_GPIO, PWM_CAPTURE_GPIO);
    } else if (strncmp(line, "baud ", 5) == 0) {
        uint32_t baud;
        if (!parse_u32(line + 5, &baud) || !baud_is_supported(baud)) {
            printf("ERR unsupported baud\r\n");
        } else {
            ESP_ERROR_CHECK(uart_set_baudrate(PEER_UART_PORT, baud));
            s_peer_baud = baud;
            printf("OK UART1 baud=%" PRIu32 "\r\n", baud);
        }
    } else if (strncmp(line, "send ascii ", 11) == 0) {
        peer_uart_write_text(line + 11);
        peer_uart_write_text("\r\n");
        printf("OK ASCII sent\r\n");
    } else if (strncmp(line, "send hex ", 9) == 0) {
        send_hex_text(line + 9);
    } else if (strcmp(line, "send binary") == 0) {
        send_stream_sample(STREAM_BINARY);
        printf("OK binary frame sent\r\n");
    } else if (strncmp(line, "send count ", 11) == 0 || strncmp(line, "send burst ", 11) == 0) {
        uint32_t count;
        if (!parse_u32(line + 11, &count) || count == 0 || count > 1000000) {
            printf("ERR byte count must be 1..1000000\r\n");
        } else {
            send_count_sequence(count);
            printf("OK sent %" PRIu32 " sequence bytes\r\n", count);
        }
    } else if (strcmp(line, "send train") == 0) {
        send_training_frame();
        printf("OK training frame and AT sent\r\n");
    } else if (strncmp(line, "freq ", 5) == 0) {
        configure_named_wave("freq", &s_frequency_output, line + 5);
    } else if (strncmp(line, "scope ", 6) == 0) {
        configure_named_wave("scope", &s_scope_output, line + 6);
    } else if (strncmp(line, "capture ", 8) == 0) {
        const char *mode = line + 8;
        if (strcmp(mode, "on") == 0) {
            s_capture_auto_report = true;
            printf("OK capture auto report on\r\n");
        } else if (strcmp(mode, "off") == 0) {
            s_capture_auto_report = false;
            printf("OK capture auto report off\r\n");
        } else if (strcmp(mode, "report") == 0) {
            capture_report();
        } else {
            printf("ERR usage: capture on|off|report\r\n");
        }
    } else if (strncmp(line, "train", 5) == 0 && (line[5] == '\0' || line[5] == ' ')) {
        uint32_t interval = 1000;
        if (line[5] == ' ' && (!parse_u32(line + 6, &interval) || interval < 100 || interval > 60000)) {
            printf("ERR train interval must be 100..60000 ms\r\n");
            return;
        }
        s_stream_interval_ms = interval;
        s_stream_mode = STREAM_TRAIN;
        printf("OK periodic training interval=%" PRIu32 "ms\r\n", interval);
    } else if (strncmp(line, "stream ", 7) == 0) {
        char *save = NULL;
        char *mode = strtok_r(line + 7, " ", &save);
        char *arg1 = strtok_r(NULL, " ", &save);
        char *arg2 = strtok_r(NULL, " ", &save);
        stream_mode_t selected = STREAM_OFF;
        if (strcmp(mode, "off") == 0) selected = STREAM_OFF;
        else if (strcmp(mode, "ascii") == 0) selected = STREAM_ASCII;
        else if (strcmp(mode, "hex") == 0) selected = STREAM_HEX;
        else if (strcmp(mode, "binary") == 0) selected = STREAM_BINARY;
        else if (strcmp(mode, "count") == 0) selected = STREAM_COUNT;
        else if (strcmp(mode, "burst") == 0) selected = STREAM_BURST;
        else {
            printf("ERR unknown stream mode\r\n");
            return;
        }

        uint32_t interval = 1000;
        if (selected == STREAM_BURST) {
            uint32_t bytes;
            if (!parse_u32(arg1, &bytes) || bytes == 0 || bytes > 1000000) {
                printf("ERR burst bytes must be 1..1000000\r\n");
                return;
            }
            s_stream_burst_bytes = bytes;
            if (arg2 != NULL && !parse_u32(arg2, &interval)) {
                printf("ERR invalid interval\r\n");
                return;
            }
        } else if (arg1 != NULL && !parse_u32(arg1, &interval)) {
            printf("ERR invalid interval\r\n");
            return;
        }
        if (selected != STREAM_OFF && (interval < 10 || interval > 60000)) {
            printf("ERR interval must be 10..60000 ms\r\n");
            return;
        }
        s_stream_interval_ms = interval;
        s_stream_mode = selected;
        printf("OK stream=%d interval=%" PRIu32 "ms\r\n", (int)selected, interval);
    } else {
        printf("ERR unknown command; type help\r\n");
    }
}

static void command_task(void *argument)
{
    (void)argument;
    char line[COMMAND_LINE_SIZE];
    while (true) {
        if (fgets(line, sizeof(line), stdin) != NULL) {
            handle_control_command(line);
        } else {
            clearerr(stdin);
            vTaskDelay(pdMS_TO_TICKS(20));
        }
    }
}

static void capture_report_task(void *argument)
{
    (void)argument;
    while (true) {
        vTaskDelay(pdMS_TO_TICKS(1000));
        if (s_capture_auto_report) {
            capture_report();
        }
    }
}

static void uart1_init(void)
{
    uart_config_t config = {
        .baud_rate = (int)s_peer_baud,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    ESP_ERROR_CHECK(uart_driver_install(PEER_UART_PORT, UART_RX_BUFFER_SIZE,
                                        UART_TX_BUFFER_SIZE, 0, NULL, 0));
    ESP_ERROR_CHECK(uart_param_config(PEER_UART_PORT, &config));
    ESP_ERROR_CHECK(uart_set_pin(PEER_UART_PORT, PEER_UART_TX_GPIO, PEER_UART_RX_GPIO,
                                 UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));
    /* Keep the peer RX at the UART idle level while STM32 PA2 is high impedance. */
    ESP_ERROR_CHECK(gpio_set_pull_mode(PEER_UART_RX_GPIO, GPIO_PULLUP_ONLY));
}

void app_main(void)
{
    setvbuf(stdin, NULL, _IONBF, 0);
    setvbuf(stdout, NULL, _IONBF, 0);

    uart1_init();
    wave_output_init(&s_frequency_output);
    wave_output_init(&s_scope_output);
    capture_init();

    ESP_LOGI(TAG, "STM32 Pocket peer firmware %s", PEER_VERSION);
    ESP_LOGI(TAG, "UART0 console=115200 GPIO1/UART1_TX GPIO2/UART1_RX baud=%" PRIu32, s_peer_baud);
    ESP_LOGI(TAG, "GPIO40 frequency output LOW; GPIO21 scope output LOW; GPIO42 capture input");
    ESP_LOGI(TAG, "All external I/O uses 3.3V logic. Confirm pin breakout and common ground before wiring.");
    print_help();

    xTaskCreate(command_task, "control", 4096, NULL, 6, NULL);
    xTaskCreate(uart1_rx_task, "uart1_rx", 4096, NULL, 8, NULL);
    xTaskCreate(stream_task, "stream", 4096, NULL, 7, NULL);
    xTaskCreate(capture_report_task, "capture_report", 3072, NULL, 5, NULL);
}
