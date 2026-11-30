#ifndef APP_TETRIS_H
#define APP_TETRIS_H

#include <stdbool.h>
#include <stdint.h>

#include "bsp_key.h"

typedef enum {
    APP_TETRIS_KEY_IGNORED = 0,
    APP_TETRIS_KEY_HANDLED,
    APP_TETRIS_KEY_EXIT,
} AppTetrisKeyResult_t;

void app_tetris_enter(void);
bool app_tetris_update(uint32_t now_ms);
AppTetrisKeyResult_t app_tetris_handle_key(KeyEvent_t event);
void app_tetris_render(void);

#endif
