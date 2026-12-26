///
/// @file kct_guition_prism_game.h
///
/// @brief Hardware-independent mixed-polyomino falling-block game.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#ifndef KCT_GUITION_PRISM_GAME_H
#define KCT_GUITION_PRISM_GAME_H

#include <stdbool.h>
#include <stdint.h>

enum
{
    KCT_PRISM_COLUMNS = 12,
    KCT_PRISM_ROWS = 15,
    KCT_PRISM_SHAPES = 8,
    KCT_PRISM_NEXT = 2,
    KCT_PRISM_CELL = 12,
    KCT_PRISM_BOARD_WIDTH = KCT_PRISM_COLUMNS * KCT_PRISM_CELL,
    KCT_PRISM_BOARD_HEIGHT = KCT_PRISM_ROWS * KCT_PRISM_CELL,
    KCT_PRISM_CLEAR_MS = 180,
    KCT_PRISM_LOCK_MS = 350,
    KCT_PRISM_LOCK_RESETS = 8,
    KCT_PRISM_ROWS_PER_LEVEL = 6,
    KCT_PRISM_MAX_LEVEL = 15
};

typedef enum
{
    KCT_PRISM_READY,
    KCT_PRISM_RUNNING,
    KCT_PRISM_PAUSED,
    KCT_PRISM_OVER
} kct_guition_prism_phase;

typedef enum
{
    KCT_PRISM_LEFT,
    KCT_PRISM_ROTATE_LEFT,
    KCT_PRISM_DOWN,
    KCT_PRISM_DROP,
    KCT_PRISM_ROTATE_RIGHT,
    KCT_PRISM_RIGHT,
    KCT_PRISM_CONTROL_COUNT
} kct_guition_prism_control;

/// @brief A compact 4 x 4 mask, indexed by row then column.
typedef struct
{
    uint16_t mask;
    uint8_t width;
    uint8_t height;
} kct_guition_prism_shape;

typedef struct
{
    uint8_t kind;
    uint8_t rotation;
    int x;
    int y;
} kct_guition_prism_piece;

/// @brief The complete game is caller-owned; no game-logic allocation is necessary.
typedef struct
{
    uint8_t cells[KCT_PRISM_ROWS][KCT_PRISM_COLUMNS];
    kct_guition_prism_piece piece;
    uint8_t next[KCT_PRISM_NEXT];
    uint8_t bag[KCT_PRISM_SHAPES];
    uint8_t bag_index;
    uint32_t random_state;
    kct_guition_prism_phase phase;
    uint32_t score;
    uint32_t best;
    uint32_t rows;
    uint32_t combo;
    uint16_t clear_mask;
    uint32_t clear_microseconds;
    uint32_t fall_microseconds;
    uint32_t lock_microseconds;
    uint8_t lock_resets;
    uint64_t last_microseconds;
} kct_guition_prism_game;

kct_guition_prism_shape kct_guition_prism_shape_at(unsigned int kind, unsigned int rotation);

bool kct_guition_prism_fits(const kct_guition_prism_game *game, kct_guition_prism_piece piece);

int kct_guition_prism_landing(const kct_guition_prism_game *game);

unsigned int kct_guition_prism_level(const kct_guition_prism_game *game);

void kct_guition_prism_initialize(kct_guition_prism_game *game, uint32_t seed, uint64_t now);

/// @brief Start, pause, resume or replay. Replay retains the session best.
void kct_guition_prism_toggle(kct_guition_prism_game *game, uint64_t now);

/// @brief Apply one control gesture. True means a visible state change.
bool kct_guition_prism_action(kct_guition_prism_game *game, kct_guition_prism_control control);

/// @brief Advance using elapsed microseconds, with at most 250 ms catch-up.
bool kct_guition_prism_advance(kct_guition_prism_game *game, uint64_t now);

#endif

// End of file.
