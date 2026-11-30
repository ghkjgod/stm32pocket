#include "app.h"

#include <stdbool.h>

#include "app_freq.h"
#include "app_pwm.h"
#include "app_scope.h"
#include "app_system.h"
#include "app_tetris.h"
#include "app_uart.h"
#include "app_voltmeter.h"
#include "bsp_key.h"
#include "gui.h"
#include "gui_modal.h"
#include "log.h"

#define HOME_ITEM_COUNT         7u
#define HOME_VISIBLE_ITEMS      5u
#define UI_REFRESH_INTERVAL_MS  50u

static const char *const g_home_items[HOME_ITEM_COUNT] = {
    "UART MONITOR", "VOLTMETER", "OSCILLOSCOPE",
    "FREQUENCY", "PWM GENERATOR", "TETRIS", "SYSTEM INFO",
};
static const PageId_t g_home_pages[HOME_ITEM_COUNT] = {
    PAGE_UART, PAGE_VOLTMETER, PAGE_SCOPE,
    PAGE_FREQ, PAGE_PWM, PAGE_TETRIS, PAGE_SYSTEM,
};

typedef enum {
    CONNECTION_UART = 0,
    CONNECTION_VOLTMETER,
    CONNECTION_SCOPE,
    CONNECTION_FREQUENCY,
    CONNECTION_PWM,
    CONNECTION_SERVO,
    CONNECTION_COUNT,
} ConnectionId_t;

typedef enum {
    MODAL_PURPOSE_NONE = 0,
    MODAL_PURPOSE_PAGE_ENTRY,
    MODAL_PURPOSE_PWM_MODE,
} ModalPurpose_t;

static const GuiModalContent_t g_connection_prompts[CONNECTION_COUNT] = {
    [CONNECTION_UART] = {
        "CONNECT UART",
        {"PA3 RX <- PEER TX", "PA2 TX -> PEER RX", "3.3V / COMMON GND"}, 3u,
    },
    [CONNECTION_VOLTMETER] = {
        "CONNECT VOLTMETER",
        {"PA0 ADC 0-3.3V", "ANALOG TEST DEFERRED", ""}, 2u,
    },
    [CONNECTION_SCOPE] = {
        "CONNECT SCOPE",
        {"PA0 <- SIGNAL OUT", "0-3.3V ONLY", ""}, 2u,
    },
    [CONNECTION_FREQUENCY] = {
        "CONNECT FREQUENCY",
        {"PA6 <- SIGNAL OUT", "0-3.3V ONLY", ""}, 2u,
    },
    [CONNECTION_PWM] = {
        "CONNECT PWM",
        {"PB6 -> METER INPUT", "3.3V / COMMON GND", ""}, 2u,
    },
    [CONNECTION_SERVO] = {
        "CONNECT SERVO",
        {"PB6 -> SERVO SIGNAL", "EXTERNAL 5V", "COMMON GND"}, 3u,
    },
};

static PageId_t g_current_page;
static uint8_t g_home_selected;
static uint8_t g_home_first_visible;
static bool g_render_pending;
static uint32_t g_next_render_ms;
static ModalPurpose_t g_modal_purpose;
static ConnectionId_t g_modal_connection;
static PageId_t g_modal_pending_page;
static AppPwmMode_t g_modal_pending_pwm_mode;

static bool deadline_reached(uint32_t now_ms, uint32_t deadline_ms)
{
    return (int32_t)(now_ms - deadline_ms) >= 0;
}

static const char *page_title(PageId_t page)
{
    switch (page) {
    case PAGE_UART: return "UART MONITOR";
    case PAGE_VOLTMETER: return "VOLTMETER";
    case PAGE_SCOPE: return "OSCILLOSCOPE";
    case PAGE_FREQ: return "FREQUENCY";
    case PAGE_PWM: return "PWM GENERATOR";
    case PAGE_TETRIS: return "TETRIS";
    case PAGE_SYSTEM: return "SYSTEM INFO";
    case PAGE_HOME:
    case PAGE_COUNT:
    default: return "MINI DEBUG TOOL";
    }
}

static bool page_connection(PageId_t page, ConnectionId_t *connection)
{
    switch (page) {
    case PAGE_UART: *connection = CONNECTION_UART; return true;
    case PAGE_VOLTMETER: *connection = CONNECTION_VOLTMETER; return true;
    case PAGE_SCOPE: *connection = CONNECTION_SCOPE; return true;
    case PAGE_FREQ: *connection = CONNECTION_FREQUENCY; return true;
    case PAGE_PWM: *connection = CONNECTION_PWM; return true;
    case PAGE_HOME:
    case PAGE_TETRIS:
    case PAGE_SYSTEM:
    case PAGE_COUNT:
    default: return false;
    }
}

static void show_page_connection_modal(PageId_t page)
{
    ConnectionId_t connection;

    if (page_connection(page, &connection)) {
        g_modal_connection = connection;
        g_modal_pending_page = page;
        g_modal_purpose = MODAL_PURPOSE_PAGE_ENTRY;
        g_render_pending = true;
        LOG_INFO("Connection prompt %s", page_title(page));
    }
}

static void show_pwm_mode_modal(AppPwmMode_t mode)
{
    g_modal_pending_pwm_mode = mode;
    g_modal_connection = (mode == APP_PWM_MODE_SERVO) ?
                         CONNECTION_SERVO : CONNECTION_PWM;
    g_modal_purpose = MODAL_PURPOSE_PWM_MODE;
    g_render_pending = true;
    LOG_INFO("Connection prompt %s",
             (mode == APP_PWM_MODE_SERVO) ? "SERVO" : "PWM");
}

static void enter_page(PageId_t page)
{
    if (page < PAGE_COUNT) {
        if (g_current_page == PAGE_UART) {
            app_uart_leave();
        } else if (g_current_page == PAGE_VOLTMETER) {
            app_voltmeter_leave();
        } else if (g_current_page == PAGE_SCOPE) {
            app_scope_leave();
        } else if (g_current_page == PAGE_FREQ) {
            app_freq_leave();
        } else if (g_current_page == PAGE_PWM) {
            app_pwm_leave();
        }
        g_current_page = page;
        if (g_current_page == PAGE_UART) {
            app_uart_enter();
        } else if (g_current_page == PAGE_VOLTMETER) {
            app_voltmeter_enter();
        } else if (g_current_page == PAGE_SCOPE) {
            app_scope_enter();
        } else if (g_current_page == PAGE_FREQ) {
            app_freq_enter();
        } else if (g_current_page == PAGE_PWM) {
            app_pwm_enter();
        } else if (g_current_page == PAGE_TETRIS) {
            app_tetris_enter();
        } else if (g_current_page == PAGE_SYSTEM) {
            app_system_enter();
        }
        g_render_pending = true;
        LOG_INFO("Enter %s", page_title(page));
    }
}

static void handle_home_key(KeyEvent_t event)
{
    if ((event == KEY_EVENT_UP) && (g_home_selected > 0u)) {
        --g_home_selected;
    } else if ((event == KEY_EVENT_DOWN) &&
               (g_home_selected + 1u < HOME_ITEM_COUNT)) {
        ++g_home_selected;
    } else if (event == KEY_EVENT_OK) {
        const PageId_t page = g_home_pages[g_home_selected];

        ConnectionId_t connection;

        if (page_connection(page, &connection)) {
            show_page_connection_modal(page);
        } else {
            enter_page(page);
        }
        return;
    } else {
        return;
    }
    if (g_home_selected < g_home_first_visible) {
        g_home_first_visible = g_home_selected;
    } else if (g_home_selected >=
               (uint8_t)(g_home_first_visible + HOME_VISIBLE_ITEMS)) {
        g_home_first_visible = (uint8_t)(g_home_selected -
                                         HOME_VISIBLE_ITEMS + 1u);
    }
    g_render_pending = true;
}

static void handle_modal_key(KeyEvent_t event)
{
    if (event == KEY_EVENT_OK) {
        const ModalPurpose_t purpose = g_modal_purpose;

        g_modal_purpose = MODAL_PURPOSE_NONE;
        if (purpose == MODAL_PURPOSE_PAGE_ENTRY) {
            enter_page(g_modal_pending_page);
        } else if (purpose == MODAL_PURPOSE_PWM_MODE) {
            app_pwm_confirm_mode(g_modal_pending_pwm_mode);
        }
        g_render_pending = true;
    } else if (event == KEY_EVENT_BACK) {
        const ModalPurpose_t purpose = g_modal_purpose;

        g_modal_purpose = MODAL_PURPOSE_NONE;
        if (purpose == MODAL_PURPOSE_PWM_MODE) {
            enter_page(PAGE_HOME);
        }
        g_render_pending = true;
        LOG_INFO("Connection prompt cancelled");
    }
}

static void handle_key(KeyEvent_t event)
{
    LOG_TAG("KEY", "%s", bsp_key_event_name(event));
    if (g_modal_purpose != MODAL_PURPOSE_NONE) {
        handle_modal_key(event);
        return;
    }
    if (g_current_page == PAGE_HOME) {
        handle_home_key(event);
    } else if (g_current_page == PAGE_UART) {
        const AppUartKeyResult_t result = app_uart_handle_key(event);

        if (result == APP_UART_KEY_EXIT) {
            enter_page(PAGE_HOME);
        } else if (result == APP_UART_KEY_HANDLED) {
            g_render_pending = true;
        }
    } else if (g_current_page == PAGE_VOLTMETER) {
        if (app_voltmeter_handle_key(event)) {
            enter_page(PAGE_HOME);
        } else {
            g_render_pending = true;
        }
    } else if (g_current_page == PAGE_SCOPE) {
        if (app_scope_handle_key(event)) {
            enter_page(PAGE_HOME);
        }
    } else if (g_current_page == PAGE_FREQ) {
        if (app_freq_handle_key(event)) {
            enter_page(PAGE_HOME);
        }
    } else if (g_current_page == PAGE_PWM) {
        const AppPwmKeyResult_t result = app_pwm_handle_key(event);

        if (result == APP_PWM_KEY_EXIT) {
            enter_page(PAGE_HOME);
        } else if (result == APP_PWM_KEY_REQUEST_PWM_MODAL) {
            show_pwm_mode_modal(APP_PWM_MODE_PWM);
        } else if (result == APP_PWM_KEY_REQUEST_SERVO_MODAL) {
            show_pwm_mode_modal(APP_PWM_MODE_SERVO);
        } else if (result == APP_PWM_KEY_HANDLED) {
            g_render_pending = true;
        }
    } else if (g_current_page == PAGE_SYSTEM) {
        if (app_system_handle_key(event)) {
            enter_page(PAGE_HOME);
        }
    } else if (g_current_page == PAGE_TETRIS) {
        const AppTetrisKeyResult_t result = app_tetris_handle_key(event);

        if (result == APP_TETRIS_KEY_EXIT) {
            enter_page(PAGE_HOME);
        } else if (result == APP_TETRIS_KEY_HANDLED) {
            g_render_pending = true;
        }
    } else if (event == KEY_EVENT_BACK) {
        enter_page(PAGE_HOME);
    }
}

static void render_home(void)
{
    GUI_DrawString(16u, 0u, "MINI DEBUG TOOL");
    GUI_DrawLine(0, 9, 127, 9, true);
    GUI_DrawMenu(g_home_items, HOME_ITEM_COUNT, g_home_selected,
                 g_home_first_visible, HOME_VISIBLE_ITEMS, 18u);
}

static void render_placeholder(void)
{
    GUI_DrawString(0u, 0u, page_title(g_current_page));
    GUI_DrawLine(0, 9, 127, 9, true);
    GUI_DrawString(28u, 26u, "COMING SOON");
    GUI_DrawString(0u, 55u, "BACK: HOME");
}

void app_init(void)
{
    g_current_page = PAGE_HOME;
    g_home_selected = 0u;
    g_home_first_visible = 0u;
    g_render_pending = true;
    g_next_render_ms = 0u;
    g_modal_purpose = MODAL_PURPOSE_NONE;
    LOG_INFO("APP initialized");
}

void app_update(uint32_t now_ms)
{
    KeyEvent_t event;

    (void)now_ms;
    do {
        event = Key_GetEvent();
        if (event != KEY_EVENT_NONE) {
            handle_key(event);
        }
    } while (event != KEY_EVENT_NONE);
    if (g_modal_purpose != MODAL_PURPOSE_NONE) {
        return;
    }
    if ((g_current_page == PAGE_UART) && app_uart_update(now_ms)) {
        g_render_pending = true;
    } else if ((g_current_page == PAGE_VOLTMETER) &&
               app_voltmeter_update(now_ms)) {
        g_render_pending = true;
    } else if ((g_current_page == PAGE_SCOPE) && app_scope_update(now_ms)) {
        g_render_pending = true;
    } else if ((g_current_page == PAGE_FREQ) && app_freq_update(now_ms)) {
        g_render_pending = true;
    } else if ((g_current_page == PAGE_SYSTEM) && app_system_update(now_ms)) {
        g_render_pending = true;
    } else if ((g_current_page == PAGE_TETRIS) &&
               app_tetris_update(now_ms)) {
        g_render_pending = true;
    }
}

void app_render(uint32_t now_ms)
{
    if (!g_render_pending || !deadline_reached(now_ms, g_next_render_ms)) {
        return;
    }
    GUI_Clear();
    if (g_modal_purpose != MODAL_PURPOSE_NONE) {
        GUI_ModalRender(&g_connection_prompts[g_modal_connection]);
    } else if (g_current_page == PAGE_HOME) {
        render_home();
    } else if (g_current_page == PAGE_UART) {
        app_uart_render();
    } else if (g_current_page == PAGE_VOLTMETER) {
        app_voltmeter_render();
    } else if (g_current_page == PAGE_SCOPE) {
        app_scope_render();
    } else if (g_current_page == PAGE_FREQ) {
        app_freq_render();
    } else if (g_current_page == PAGE_PWM) {
        app_pwm_render();
    } else if (g_current_page == PAGE_SYSTEM) {
        app_system_render();
    } else if (g_current_page == PAGE_TETRIS) {
        app_tetris_render();
    } else {
        render_placeholder();
    }
    GUI_Flush();
    g_render_pending = false;
    g_next_render_ms = now_ms + UI_REFRESH_INTERVAL_MS;
}

PageId_t app_current_page(void) { return g_current_page; }
void app_request_render(void) { g_render_pending = true; }
