#include "app_uart.h"

#include <stddef.h>

#include "bsp_led.h"
#include "bsp_uart.h"
#include "gui.h"
#include "log.h"
#include "system_time.h"

#define UART_SETTING_COUNT 3u
#define UART_TEXT_ROWS     4u
#define UART_TEXT_COLUMNS  21u
#define UART_HEX_PER_LINE  6u
#define UART_DRAIN_LIMIT   256u
#define UART_AUTO_VERIFY_TIMEOUT_MS 1000u
#define UART_AT_TIMEOUT_MS 1500u
#define UART_AT_RESPONSE_COLUMNS 21u

typedef enum {
    UART_MODE_ASCII = 0,
    UART_MODE_HEX,
} UartDisplayMode_t;

typedef enum {
    UART_AUTO_OFF = 0,
    UART_AUTO_DETECTING,
    UART_AUTO_VERIFYING,
    UART_AUTO_SUCCESS,
    UART_AUTO_TIMEOUT,
    UART_AUTO_NO_MATCH,
    UART_AUTO_NO_AT,
} UartAutoUiState_t;

typedef enum {
    UART_AT_IDLE = 0,
    UART_AT_WAITING,
    UART_AT_OK,
    UART_AT_ERROR,
    UART_AT_TIMEOUT,
    UART_AT_TX_FULL,
} UartAtResult_t;

static const uint32_t g_baud_rates[] = {
    1200u, 2400u, 4800u, 9600u, 19200u,
    38400u, 57600u, 115200u, 230400u, 460800u,
    921600u,
};

static const char *const g_at_presets[] = {
    "AT", "ATI", "AT+GMR", "AT+CSQ", "AT+CREG?",
    "AT+COPS?", "AT+CPIN?", "AT+RST", "AT+INFO", "AT+BAUD?",
};

#define UART_BAUD_COUNT ((uint8_t)(sizeof(g_baud_rates) / sizeof(g_baud_rates[0])))
#define UART_AUTO_INDEX UART_BAUD_COUNT

static uint8_t g_setting_selected;
static uint8_t g_baud_index;
static UartDisplayMode_t g_display_mode;
static bool g_monitor_active;
static bool g_paused;
static bool g_auto_screen_active;
static UartAutoUiState_t g_auto_state;
static UartAutoBaudResult_t g_auto_result;
static uint32_t g_auto_verify_deadline_ms;
static uint8_t g_auto_verify_index;
static bool g_at_screen_active;
static uint8_t g_at_selected;
static uint8_t g_at_last_selected;
static UartAtResult_t g_at_result;
static uint32_t g_at_deadline_ms;
static char g_at_line[UART_AT_RESPONSE_COLUMNS + 1u];
static char g_at_detail[UART_AT_RESPONSE_COLUMNS + 1u];
static uint8_t g_at_line_length;
static char g_lines[UART_TEXT_ROWS][UART_TEXT_COLUMNS + 1u];
static uint8_t g_line_column;
static uint8_t g_hex_bytes_in_line;

static void clear_lines(void)
{
    size_t row;
    size_t column;

    for (row = 0u; row < UART_TEXT_ROWS; ++row) {
        for (column = 0u; column <= UART_TEXT_COLUMNS; ++column) {
            g_lines[row][column] = '\0';
        }
    }
    g_line_column = 0u;
    g_hex_bytes_in_line = 0u;
}

static void next_line(void)
{
    size_t row;
    size_t column;

    for (row = 0u; row + 1u < UART_TEXT_ROWS; ++row) {
        for (column = 0u; column <= UART_TEXT_COLUMNS; ++column) {
            g_lines[row][column] = g_lines[row + 1u][column];
        }
    }
    for (column = 0u; column <= UART_TEXT_COLUMNS; ++column) {
        g_lines[UART_TEXT_ROWS - 1u][column] = '\0';
    }
    g_line_column = 0u;
    g_hex_bytes_in_line = 0u;
}

static void append_character(char character)
{
    if (g_line_column >= UART_TEXT_COLUMNS) {
        next_line();
    }
    g_lines[UART_TEXT_ROWS - 1u][g_line_column++] = character;
    g_lines[UART_TEXT_ROWS - 1u][g_line_column] = '\0';
}

static void append_ascii(uint8_t value)
{
    if (value == '\n') {
        next_line();
    } else if (value != '\r') {
        append_character(((value >= 32u) && (value <= 126u)) ?
                         (char)value : '.');
    }
}

static void append_hex(uint8_t value)
{
    static const char digits[] = "0123456789ABCDEF";

    if (g_hex_bytes_in_line >= UART_HEX_PER_LINE) {
        next_line();
    }
    append_character(digits[value >> 4u]);
    append_character(digits[value & 0x0Fu]);
    ++g_hex_bytes_in_line;
    if (g_hex_bytes_in_line < UART_HEX_PER_LINE) {
        append_character(' ');
    }
}

static uint8_t baud_index_for_rate(uint32_t baud_rate)
{
    uint8_t index;

    for (index = 0u; index < UART_BAUD_COUNT; ++index) {
        if (g_baud_rates[index] == baud_rate) {
            return index;
        }
    }
    return 7u;
}

static void start_autobaud(void)
{
    const uint32_t now_ms = system_millis();

    clear_lines();
    g_auto_result.baud_rate = 0u;
    g_auto_result.error_permille = 0u;
    g_auto_result.confidence_percent = 0u;
    g_auto_result.inlier_count = 0u;
    g_auto_verify_index = 0u;
    g_auto_screen_active = true;
    g_auto_state = UART_AUTO_DETECTING;
    bsp_uart2_autobaud_start(now_ms);
    LOG_INFO("UART AUTO detecting 0x55 on PA3");
}

static bool scan_autobaud_verification(uint8_t value)
{
    static const uint8_t pattern[] = {'A', 'T', '\r', '\n'};

    if (value == pattern[g_auto_verify_index]) {
        ++g_auto_verify_index;
        if (g_auto_verify_index == sizeof(pattern)) {
            return true;
        }
    } else {
        g_auto_verify_index = (value == pattern[0]) ? 1u : 0u;
    }
    return false;
}

static bool text_equals(const char *left, const char *right)
{
    while ((*left != '\0') && (*left == *right)) {
        ++left;
        ++right;
    }
    return *left == *right;
}

static void copy_text(char *destination, uint8_t capacity, const char *source)
{
    uint8_t index = 0u;

    if (capacity == 0u) {
        return;
    }
    while ((index + 1u < capacity) && (source[index] != '\0')) {
        destination[index] = source[index];
        ++index;
    }
    destination[index] = '\0';
}

static void send_at_preset(void)
{
    uint8_t frame[20];
    uint16_t length = 0u;
    const char *const command = g_at_presets[g_at_selected];

    while ((command[length] != '\0') && (length + 2u < sizeof(frame))) {
        frame[length] = (uint8_t)command[length];
        ++length;
    }
    frame[length++] = '\r';
    frame[length++] = '\n';
    g_at_last_selected = g_at_selected;
    g_at_line_length = 0u;
    g_at_line[0] = '\0';
    g_at_detail[0] = '\0';
    if (bsp_uart2_write(frame, length)) {
        g_at_result = UART_AT_WAITING;
        g_at_deadline_ms = system_millis() + UART_AT_TIMEOUT_MS;
        LOG_INFO("UART2 TX %s", command);
    } else {
        g_at_result = UART_AT_TX_FULL;
        LOG_WARN("UART2 TX ring full for %s", command);
    }
}

static bool consume_at_response(uint8_t value)
{
    if (value == '\r') {
        return false;
    }
    if (value == '\n') {
        bool changed = false;

        if (g_at_line_length != 0u) {
            g_at_line[g_at_line_length] = '\0';
            if (text_equals(g_at_line, "OK")) {
                g_at_result = UART_AT_OK;
                changed = true;
            } else if (text_equals(g_at_line, "ERROR")) {
                g_at_result = UART_AT_ERROR;
                changed = true;
            } else {
                copy_text(g_at_detail, (uint8_t)sizeof(g_at_detail), g_at_line);
                changed = true;
            }
        }
        g_at_line_length = 0u;
        g_at_line[0] = '\0';
        return changed;
    }
    if ((value >= 32u) && (value <= 126u)) {
        if (g_at_line_length < UART_AT_RESPONSE_COLUMNS) {
            g_at_line[g_at_line_length++] = (char)value;
        }
    } else {
        g_at_line_length = 0u;
    }
    return false;
}

static void change_setting(int8_t direction)
{
    if (g_setting_selected == 0u) {
        if ((direction < 0) && (g_baud_index > 0u)) {
            --g_baud_index;
        } else if ((direction > 0) &&
                   (g_baud_index < UART_AUTO_INDEX)) {
            ++g_baud_index;
        } else {
            return;
        }
        if (g_baud_index < UART_BAUD_COUNT) {
            bsp_uart2_set_baud(g_baud_rates[g_baud_index]);
            LOG_INFO("UART2 Baud=%lu",
                     (unsigned long)g_baud_rates[g_baud_index]);
        } else {
            LOG_INFO("UART2 Baud=AUTO");
        }
    } else if (g_setting_selected == 1u) {
        g_display_mode = (g_display_mode == UART_MODE_ASCII) ?
                         UART_MODE_HEX : UART_MODE_ASCII;
    }
}

static void open_at_presets(void)
{
    g_at_screen_active = true;
    bsp_uart2_clear();
    LOG_INFO("UART AT commands opened");
}

static void render_settings(void)
{
    GUI_DrawString(25u, 0u, "UART SETUP");
    GUI_DrawLine(0, 9, 127, 9, true);
    GUI_DrawString(0u, 14u, (g_setting_selected == 0u) ? ">" : " ");
    GUI_DrawString(7u, 14u, "BAUD");
    if (g_baud_index == UART_AUTO_INDEX) {
        GUI_DrawString(55u, 14u, "AUTO");
    } else {
        GUI_DrawNumber(55u, 14u, (int32_t)g_baud_rates[g_baud_index]);
    }
    GUI_DrawString(0u, 27u, (g_setting_selected == 1u) ? ">" : " ");
    GUI_DrawString(7u, 27u, "DISPLAY");
    GUI_DrawString(55u, 27u,
                   (g_display_mode == UART_MODE_ASCII) ? "ASCII" : "HEX");
    GUI_DrawString(0u, 40u, (g_setting_selected == 2u) ? ">" : " ");
    GUI_DrawString(7u, 40u, "AT COMMANDS >");
    GUI_DrawString(0u, 55u,
                   (g_setting_selected == 2u) ?
                   "OK:OPEN Q:BACK" : "OK:MON Q:BACK");
}

static void render_monitor(void)
{
    uint8_t row;

    GUI_DrawString(0u, 0u, g_paused ? "UART PAUSE" : "UART RX");
    GUI_DrawNumber(72u, 0u, (int32_t)bsp_uart2_baud());
    GUI_DrawLine(0, 9, 127, 9, true);
    for (row = 0u; row < UART_TEXT_ROWS; ++row) {
        GUI_DrawString(0u, (uint8_t)(14u + (row * 9u)), g_lines[row]);
    }
    GUI_DrawString(0u, 55u, "RX:");
    GUI_DrawNumber(18u, 55u, (int32_t)bsp_uart2_rx_count());
    GUI_DrawString(72u, 55u, "<CLR OK >AT");
}

static void render_autobaud(void)
{
    const char *status = "DETECTING...";

    GUI_DrawString(25u, 0u, "UART AUTO");
    GUI_DrawLine(0, 9, 127, 9, true);
    if (g_auto_state == UART_AUTO_VERIFYING) {
        status = "VERIFY AT...";
    } else if (g_auto_state == UART_AUTO_SUCCESS) {
        status = "AT VERIFIED";
    } else if (g_auto_state == UART_AUTO_TIMEOUT) {
        status = "TIMEOUT";
    } else if (g_auto_state == UART_AUTO_NO_MATCH) {
        status = "NO MATCH";
    } else if (g_auto_state == UART_AUTO_NO_AT) {
        status = "AT TIMEOUT";
    }
    GUI_DrawString(0u, 14u, status);

    if ((g_auto_state == UART_AUTO_VERIFYING) ||
        (g_auto_state == UART_AUTO_SUCCESS) ||
        (g_auto_state == UART_AUTO_NO_AT)) {
        GUI_DrawString(0u, 25u, "BAUD:");
        GUI_DrawNumber(36u, 25u, (int32_t)g_auto_result.baud_rate);
        GUI_DrawString(0u, 36u, "ERR:");
        GUI_DrawNumber(30u, 36u, g_auto_result.error_permille / 10u);
        GUI_DrawString(48u, 36u, ".");
        GUI_DrawNumber(54u, 36u, g_auto_result.error_permille % 10u);
        GUI_DrawString(62u, 36u, "%");
        GUI_DrawString(78u, 36u, "C:");
        GUI_DrawNumber(90u, 36u, g_auto_result.confidence_percent);
        GUI_DrawString(108u, 36u, "%");
    } else if (g_auto_state == UART_AUTO_DETECTING) {
        GUI_DrawString(0u, 27u, "SEND 0X55 ON PA3");
        GUI_DrawString(0u, 39u, "LIMIT:3S");
    }

    if (g_auto_state == UART_AUTO_SUCCESS) {
        GUI_DrawString(0u, 55u, "OK:MON  BACK");
    } else if ((g_auto_state == UART_AUTO_TIMEOUT) ||
               (g_auto_state == UART_AUTO_NO_MATCH) ||
               (g_auto_state == UART_AUTO_NO_AT)) {
        GUI_DrawString(0u, 55u, "OK:RETRY BACK");
    } else {
        GUI_DrawString(0u, 55u, "BACK:CANCEL");
    }
}

static void render_at_presets(void)
{
    const char *result = "IDLE";

    if (g_at_result == UART_AT_WAITING) {
        result = "WAIT";
    } else if (g_at_result == UART_AT_OK) {
        result = "OK";
    } else if (g_at_result == UART_AT_ERROR) {
        result = "ERROR";
    } else if (g_at_result == UART_AT_TIMEOUT) {
        result = "TIMEOUT";
    } else if (g_at_result == UART_AT_TX_FULL) {
        result = "TX FULL";
    }

    GUI_DrawString(0u, 0u, "AT CMD");
    GUI_DrawString(36u, 0u, "T:");
    GUI_DrawNumber(48u, 0u, (int32_t)bsp_uart2_tx_count());
    GUI_DrawString(84u, 0u, "R:");
    GUI_DrawNumber(96u, 0u, (int32_t)bsp_uart2_rx_count());
    GUI_DrawLine(0, 9, 127, 9, true);
    GUI_DrawString(0u, 12u, ">");
    GUI_DrawString(8u, 12u, g_at_presets[g_at_selected]);
    GUI_DrawString(0u, 22u, "W/S:SEL E:SEND Q:BACK");
    GUI_DrawString(0u, 32u, "LAST:");
    if (g_at_result == UART_AT_IDLE) {
        GUI_DrawString(32u, 32u, "--");
    } else {
        GUI_DrawString(32u, 32u, g_at_presets[g_at_last_selected]);
    }
    GUI_DrawString(0u, 42u, "RESP:");
    GUI_DrawString(32u, 42u, result);
    if (g_at_detail[0] != '\0') {
        GUI_DrawString(0u, 52u, g_at_detail);
    }
}

void app_uart_enter(void)
{
    g_setting_selected = 0u;
    g_baud_index = 7u;
    g_display_mode = UART_MODE_ASCII;
    g_monitor_active = false;
    g_paused = false;
    g_auto_screen_active = false;
    g_auto_state = UART_AUTO_OFF;
    g_at_screen_active = false;
    g_at_selected = 0u;
    g_at_last_selected = 0u;
    g_at_result = UART_AT_IDLE;
    g_at_line_length = 0u;
    g_at_line[0] = '\0';
    g_at_detail[0] = '\0';
    clear_lines();
    bsp_uart2_init(g_baud_rates[g_baud_index]);
    LOG_INFO("UART2 ready Baud=%lu", (unsigned long)g_baud_rates[g_baud_index]);
}

void app_uart_leave(void)
{
    bsp_uart2_autobaud_cancel();
    bsp_uart2_stop();
}

bool app_uart_update(uint32_t now_ms)
{
    uint8_t value;
    uint16_t drained = 0u;
    bool changed = false;

    if (g_auto_screen_active) {
        if (g_auto_state == UART_AUTO_DETECTING) {
            const UartAutoBaudStatus_t status =
                bsp_uart2_autobaud_poll(now_ms, &g_auto_result);

            if (status == UART_AUTOBAUD_LOCKED) {
                g_baud_index = baud_index_for_rate(g_auto_result.baud_rate);
                g_auto_verify_index = 0u;
                g_auto_verify_deadline_ms =
                    now_ms + UART_AUTO_VERIFY_TIMEOUT_MS;
                g_auto_state = UART_AUTO_VERIFYING;
                changed = true;
                LOG_INFO("UART AUTO locked %lu error=%u.%u%% confidence=%u%%",
                         (unsigned long)g_auto_result.baud_rate,
                         g_auto_result.error_permille / 10u,
                         g_auto_result.error_permille % 10u,
                         g_auto_result.confidence_percent);
            } else if (status == UART_AUTOBAUD_TIMEOUT) {
                g_auto_state = UART_AUTO_TIMEOUT;
                changed = true;
                LOG_INFO("UART AUTO timeout");
            } else if (status == UART_AUTOBAUD_NO_MATCH) {
                g_auto_state = UART_AUTO_NO_MATCH;
                changed = true;
                LOG_INFO("UART AUTO no match");
            }
        }

        if (g_auto_state == UART_AUTO_VERIFYING) {
            while ((drained < UART_DRAIN_LIMIT) && bsp_uart2_read(&value)) {
                if (scan_autobaud_verification(value)) {
                    g_auto_state = UART_AUTO_SUCCESS;
                    changed = true;
                    LOG_INFO("UART AUTO AT verified at %lu",
                             (unsigned long)g_auto_result.baud_rate);
                    break;
                }
                ++drained;
            }
            if ((g_auto_state == UART_AUTO_VERIFYING) &&
                (int32_t)(now_ms - g_auto_verify_deadline_ms) >= 0) {
                g_auto_state = UART_AUTO_NO_AT;
                changed = true;
                LOG_INFO("UART AUTO AT validation timeout");
            }
        }
        return changed;
    }

    if (g_at_screen_active) {
        while ((drained < UART_DRAIN_LIMIT) && bsp_uart2_read(&value)) {
            if ((g_at_result == UART_AT_WAITING) &&
                consume_at_response(value)) {
                changed = true;
            }
            ++drained;
        }
        if ((g_at_result == UART_AT_WAITING) &&
            (int32_t)(now_ms - g_at_deadline_ms) >= 0) {
            g_at_result = UART_AT_TIMEOUT;
            changed = true;
            LOG_INFO("UART2 AT response timeout");
        }
        if (drained > 0u) {
            bsp_led_notify_activity();
        }
        return changed || (drained > 0u);
    }

    while ((drained < UART_DRAIN_LIMIT) && bsp_uart2_read(&value)) {
        if (g_display_mode == UART_MODE_ASCII) {
            append_ascii(value);
        } else {
            append_hex(value);
        }
        ++drained;
    }
    if (drained > 0u) {
        bsp_led_notify_activity();
    }
    return (drained > 0u) && g_monitor_active && !g_paused;
}

AppUartKeyResult_t app_uart_handle_key(KeyEvent_t event)
{
    if (g_auto_screen_active) {
        if (event == KEY_EVENT_BACK) {
            bsp_uart2_autobaud_cancel();
            g_auto_screen_active = false;
            g_auto_state = UART_AUTO_OFF;
        } else if ((event == KEY_EVENT_OK) &&
                   (g_auto_state == UART_AUTO_SUCCESS)) {
            g_auto_screen_active = false;
            g_auto_state = UART_AUTO_OFF;
            g_monitor_active = true;
            LOG_INFO("UART Monitor started after AUTO");
        } else if ((event == KEY_EVENT_OK) &&
                   ((g_auto_state == UART_AUTO_TIMEOUT) ||
                    (g_auto_state == UART_AUTO_NO_MATCH) ||
                    (g_auto_state == UART_AUTO_NO_AT))) {
            start_autobaud();
        } else {
            return APP_UART_KEY_IGNORED;
        }
        return APP_UART_KEY_HANDLED;
    }

    if (g_at_screen_active) {
        if (event == KEY_EVENT_UP) {
            if (g_at_selected > 0u) {
                --g_at_selected;
            }
        } else if (event == KEY_EVENT_DOWN) {
            if (g_at_selected + 1u <
                (sizeof(g_at_presets) / sizeof(g_at_presets[0]))) {
                ++g_at_selected;
            }
        } else if (event == KEY_EVENT_OK) {
            send_at_preset();
        } else if (event == KEY_EVENT_BACK) {
            g_at_screen_active = false;
        } else {
            return APP_UART_KEY_IGNORED;
        }
        return APP_UART_KEY_HANDLED;
    }

    if (!g_monitor_active) {
        if ((event == KEY_EVENT_UP) && (g_setting_selected > 0u)) {
            --g_setting_selected;
        } else if ((event == KEY_EVENT_DOWN) &&
                   (g_setting_selected + 1u < UART_SETTING_COUNT)) {
            ++g_setting_selected;
        } else if (event == KEY_EVENT_LEFT) {
            change_setting(-1);
        } else if (event == KEY_EVENT_RIGHT) {
            if (g_setting_selected == 2u) {
                open_at_presets();
            } else {
                change_setting(1);
            }
        } else if (event == KEY_EVENT_OK) {
            if (g_setting_selected == 2u) {
                open_at_presets();
            } else if ((g_setting_selected == 0u) &&
                       (g_baud_index == UART_AUTO_INDEX)) {
                start_autobaud();
            } else {
                g_monitor_active = true;
                LOG_INFO("UART Monitor started");
            }
        } else if (event == KEY_EVENT_BACK) {
            return APP_UART_KEY_EXIT;
        } else {
            return APP_UART_KEY_IGNORED;
        }
        return APP_UART_KEY_HANDLED;
    }

    if (event == KEY_EVENT_OK) {
        g_paused = !g_paused;
    } else if (event == KEY_EVENT_LEFT) {
        clear_lines();
        bsp_uart2_clear();
    } else if (event == KEY_EVENT_RIGHT) {
        open_at_presets();
    } else if (event == KEY_EVENT_BACK) {
        g_monitor_active = false;
        g_paused = false;
    } else {
        return APP_UART_KEY_IGNORED;
    }
    return APP_UART_KEY_HANDLED;
}

void app_uart_render(void)
{
    if (g_auto_screen_active) {
        render_autobaud();
    } else if (g_at_screen_active) {
        render_at_presets();
    } else if (g_monitor_active) {
        render_monitor();
    } else {
        render_settings();
    }
}
