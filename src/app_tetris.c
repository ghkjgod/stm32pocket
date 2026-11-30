#include "app_tetris.h"

#include <stdbool.h>
#include <stdint.h>

#include "gui.h"
#include "log.h"
#include "system_time.h"

#define TETRIS_WIDTH       10u
#define TETRIS_HEIGHT      20u
#define TETRIS_CELL_SIZE    3u
#define TETRIS_PIECE_COUNT  7u

/* Four 4x4 rotations for I, O, T, S, Z, J, and L pieces. */
static const uint16_t g_piece_masks[TETRIS_PIECE_COUNT][4] = {
    {0x00F0u, 0x2222u, 0x0F00u, 0x4444u},
    {0x0066u, 0x0066u, 0x0066u, 0x0066u},
    {0x0072u, 0x0262u, 0x0270u, 0x0232u},
    {0x0036u, 0x0462u, 0x0360u, 0x0231u},
    {0x0063u, 0x0264u, 0x0630u, 0x0132u},
    {0x0071u, 0x0226u, 0x0470u, 0x0322u},
    {0x0074u, 0x0622u, 0x0170u, 0x0223u},
};

static uint16_t g_board[TETRIS_HEIGHT];
static uint32_t g_score;
static uint32_t g_random_state;
static uint32_t g_next_drop_ms;
static uint16_t g_lines;
static int8_t g_piece_x;
static int8_t g_piece_y;
static uint8_t g_piece;
static uint8_t g_rotation;
static uint8_t g_next_piece;
static bool g_game_over;

static bool deadline_reached(uint32_t now_ms, uint32_t deadline_ms)
{
    return (int32_t)(now_ms - deadline_ms) >= 0;
}

static uint8_t random_piece(void)
{
    if (g_random_state == 0u) {
        g_random_state = 0x6D2B79F5u;
    }
    g_random_state ^= g_random_state << 13u;
    g_random_state ^= g_random_state >> 17u;
    g_random_state ^= g_random_state << 5u;
    return (uint8_t)(g_random_state % TETRIS_PIECE_COUNT);
}

static bool piece_fits(uint8_t piece, uint8_t rotation,
                       int8_t origin_x, int8_t origin_y)
{
    const uint16_t mask = g_piece_masks[piece][rotation & 3u];
    uint8_t local_y;

    for (local_y = 0u; local_y < 4u; ++local_y) {
        uint8_t local_x;

        for (local_x = 0u; local_x < 4u; ++local_x) {
            const uint16_t bit = (uint16_t)(1u <<
                                 ((local_y * 4u) + local_x));
            const int16_t board_x = (int16_t)origin_x + local_x;
            const int16_t board_y = (int16_t)origin_y + local_y;

            if ((mask & bit) == 0u) {
                continue;
            }
            if ((board_x < 0) || (board_x >= (int16_t)TETRIS_WIDTH) ||
                (board_y >= (int16_t)TETRIS_HEIGHT)) {
                return false;
            }
            if ((board_y >= 0) &&
                ((g_board[board_y] & (uint16_t)(1u << board_x)) != 0u)) {
                return false;
            }
        }
    }
    return true;
}

static void spawn_piece(void)
{
    g_piece = g_next_piece;
    g_next_piece = random_piece();
    g_rotation = 0u;
    g_piece_x = 3;
    g_piece_y = -1;
    if (!piece_fits(g_piece, g_rotation, g_piece_x, g_piece_y)) {
        g_game_over = true;
        LOG_INFO("Tetris game over Score=%lu Lines=%u",
                 (unsigned long)g_score, g_lines);
    }
}

static uint8_t clear_full_lines(void)
{
    const uint16_t full_row = (uint16_t)((1u << TETRIS_WIDTH) - 1u);
    int16_t row = (int16_t)TETRIS_HEIGHT - 1;
    uint8_t cleared = 0u;

    while (row >= 0) {
        if (g_board[row] == full_row) {
            int16_t move_row;

            for (move_row = row; move_row > 0; --move_row) {
                g_board[move_row] = g_board[move_row - 1];
            }
            g_board[0] = 0u;
            ++cleared;
        } else {
            --row;
        }
    }
    return cleared;
}

static void lock_piece(void)
{
    static const uint16_t line_scores[] = {0u, 100u, 300u, 500u, 800u};
    const uint16_t mask = g_piece_masks[g_piece][g_rotation];
    uint8_t local_y;
    bool above_board = false;

    for (local_y = 0u; local_y < 4u; ++local_y) {
        uint8_t local_x;

        for (local_x = 0u; local_x < 4u; ++local_x) {
            const uint16_t bit = (uint16_t)(1u <<
                                 ((local_y * 4u) + local_x));
            const int16_t board_x = (int16_t)g_piece_x + local_x;
            const int16_t board_y = (int16_t)g_piece_y + local_y;

            if ((mask & bit) == 0u) {
                continue;
            }
            if (board_y < 0) {
                above_board = true;
            } else {
                g_board[board_y] |= (uint16_t)(1u << board_x);
            }
        }
    }
    if (above_board) {
        g_game_over = true;
        LOG_INFO("Tetris game over Score=%lu Lines=%u",
                 (unsigned long)g_score, g_lines);
    } else {
        const uint8_t cleared = clear_full_lines();
        const uint16_t level = (uint16_t)(1u + (g_lines / 10u));

        g_score += (uint32_t)line_scores[cleared] * level;
        g_lines = (uint16_t)(g_lines + cleared);
        spawn_piece();
    }
}

static uint32_t drop_interval_ms(void)
{
    uint32_t speedup = (uint32_t)g_lines * 15u;

    if (speedup > 500u) {
        speedup = 500u;
    }
    return 600u - speedup;
}

static void new_game(void)
{
    uint8_t row;

    for (row = 0u; row < TETRIS_HEIGHT; ++row) {
        g_board[row] = 0u;
    }
    g_score = 0u;
    g_lines = 0u;
    g_game_over = false;
    g_random_state = system_millis() ^ 0xA341316Cu;
    g_next_piece = random_piece();
    spawn_piece();
    g_next_drop_ms = system_millis() + drop_interval_ms();
    LOG_INFO("Tetris new game");
}

static bool try_rotate(void)
{
    const uint8_t next_rotation = (uint8_t)((g_rotation + 1u) & 3u);

    if (piece_fits(g_piece, next_rotation, g_piece_x, g_piece_y)) {
        g_rotation = next_rotation;
        return true;
    }
    if (piece_fits(g_piece, next_rotation,
                   (int8_t)(g_piece_x - 1), g_piece_y)) {
        --g_piece_x;
        g_rotation = next_rotation;
        return true;
    }
    if (piece_fits(g_piece, next_rotation,
                   (int8_t)(g_piece_x + 1), g_piece_y)) {
        ++g_piece_x;
        g_rotation = next_rotation;
        return true;
    }
    return false;
}

void app_tetris_enter(void)
{
    new_game();
}

bool app_tetris_update(uint32_t now_ms)
{
    if (g_game_over || !deadline_reached(now_ms, g_next_drop_ms)) {
        return false;
    }
    if (piece_fits(g_piece, g_rotation, g_piece_x,
                   (int8_t)(g_piece_y + 1))) {
        ++g_piece_y;
    } else {
        lock_piece();
    }
    g_next_drop_ms = now_ms + drop_interval_ms();
    return true;
}

AppTetrisKeyResult_t app_tetris_handle_key(KeyEvent_t event)
{
    bool changed = false;

    if (event == KEY_EVENT_BACK) {
        return APP_TETRIS_KEY_EXIT;
    }
    if (g_game_over) {
        if (event == KEY_EVENT_OK) {
            new_game();
            return APP_TETRIS_KEY_HANDLED;
        }
        return APP_TETRIS_KEY_IGNORED;
    }
    if ((event == KEY_EVENT_LEFT) &&
        piece_fits(g_piece, g_rotation, (int8_t)(g_piece_x - 1),
                   g_piece_y)) {
        --g_piece_x;
        changed = true;
    } else if ((event == KEY_EVENT_RIGHT) &&
               piece_fits(g_piece, g_rotation, (int8_t)(g_piece_x + 1),
                          g_piece_y)) {
        ++g_piece_x;
        changed = true;
    } else if (event == KEY_EVENT_OK) {
        changed = try_rotate();
    } else if (event == KEY_EVENT_DOWN) {
        while (piece_fits(g_piece, g_rotation, g_piece_x,
                          (int8_t)(g_piece_y + 1))) {
            ++g_piece_y;
            g_score += 2u;
        }
        lock_piece();
        g_next_drop_ms = system_millis() + drop_interval_ms();
        changed = true;
    }
    return changed ? APP_TETRIS_KEY_HANDLED : APP_TETRIS_KEY_IGNORED;
}

static void draw_board_cell(uint8_t x, uint8_t y)
{
    GUI_FillRect((uint8_t)(1u + (x * TETRIS_CELL_SIZE)),
                 (uint8_t)(1u + (y * TETRIS_CELL_SIZE)), 2u, 2u, true);
}

static void draw_piece(uint8_t piece, uint8_t rotation,
                       int8_t origin_x, int8_t origin_y)
{
    const uint16_t mask = g_piece_masks[piece][rotation & 3u];
    uint8_t local_y;

    for (local_y = 0u; local_y < 4u; ++local_y) {
        uint8_t local_x;

        for (local_x = 0u; local_x < 4u; ++local_x) {
            const uint16_t bit = (uint16_t)(1u <<
                                 ((local_y * 4u) + local_x));
            const int16_t board_x = (int16_t)origin_x + local_x;
            const int16_t board_y = (int16_t)origin_y + local_y;

            if (((mask & bit) != 0u) && (board_x >= 0) &&
                (board_x < (int16_t)TETRIS_WIDTH) && (board_y >= 0) &&
                (board_y < (int16_t)TETRIS_HEIGHT)) {
                draw_board_cell((uint8_t)board_x, (uint8_t)board_y);
            }
        }
    }
}

static void draw_next_piece(void)
{
    const uint16_t mask = g_piece_masks[g_next_piece][0];
    uint8_t local_y;

    for (local_y = 0u; local_y < 4u; ++local_y) {
        uint8_t local_x;

        for (local_x = 0u; local_x < 4u; ++local_x) {
            const uint16_t bit = (uint16_t)(1u <<
                                 ((local_y * 4u) + local_x));

            if ((mask & bit) != 0u) {
                GUI_FillRect((uint8_t)(67u + (local_x * 3u)),
                             (uint8_t)(29u + (local_y * 3u)),
                             2u, 2u, true);
            }
        }
    }
}

void app_tetris_render(void)
{
    uint8_t row;

    GUI_DrawRect(0u, 0u, 32u, 62u, true);
    for (row = 0u; row < TETRIS_HEIGHT; ++row) {
        uint8_t column;

        for (column = 0u; column < TETRIS_WIDTH; ++column) {
            if ((g_board[row] & (uint16_t)(1u << column)) != 0u) {
                draw_board_cell(column, row);
            }
        }
    }
    if (!g_game_over) {
        draw_piece(g_piece, g_rotation, g_piece_x, g_piece_y);
    }

    GUI_DrawString(36u, 0u, "TETRIS Q:EXIT");
    GUI_DrawString(36u, 10u, "S:");
    GUI_DrawNumber(48u, 10u, (int32_t)g_score);
    GUI_DrawString(36u, 20u, "L:");
    GUI_DrawNumber(48u, 20u, g_lines);
    if (g_game_over) {
        GUI_DrawString(36u, 32u, "GAME OVER");
        GUI_DrawString(36u, 44u, "E:NEW GAME");
    } else {
        GUI_DrawString(36u, 30u, "NEXT");
        draw_next_piece();
        GUI_DrawString(36u, 43u, "E:ROT S:FAST");
        GUI_DrawString(36u, 53u, "A/D:MOVE Q:EXIT");
    }
}
