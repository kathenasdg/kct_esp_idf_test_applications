///
/// @file kct_guition_escapism_game.h
///
/// @brief Original, fixed-step brick-breaking arcade simulation.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#ifndef KCT_GUITION_ESCAPISM_GAME_H
#define KCT_GUITION_ESCAPISM_GAME_H

#include <stdbool.h>
#include <stdint.h>

enum
{
    KCT_ESCAPISM_WIDTH = 448,
    KCT_ESCAPISM_HEIGHT = 192,
    KCT_ESCAPISM_COLUMNS = 10,
    KCT_ESCAPISM_ROWS = 6,
    KCT_ESCAPISM_SECTORS = 4,
    KCT_ESCAPISM_LIVES = 3,
    KCT_ESCAPISM_BRICK_X = 15,
    KCT_ESCAPISM_BRICK_Y = 24,
    KCT_ESCAPISM_BRICK_WIDTH = 38,
    KCT_ESCAPISM_BRICK_HEIGHT = 12,
    KCT_ESCAPISM_BRICK_STEP_X = 42,
    KCT_ESCAPISM_BRICK_STEP_Y = 14,
    KCT_ESCAPISM_PADDLE_WIDTH = 76,
    KCT_ESCAPISM_PADDLE_HEIGHT = 8,
    KCT_ESCAPISM_PADDLE_Y = 173,
    KCT_ESCAPISM_BALL_RADIUS = 4,
    KCT_ESCAPISM_STEP_US = 5000,
    KCT_ESCAPISM_MAX_ELAPSED_US = 100000
};

typedef enum
{
    KCT_ESCAPISM_SERVE,
    KCT_ESCAPISM_PLAYING,
    KCT_ESCAPISM_PAUSED,
    KCT_ESCAPISM_NEXT,
    KCT_ESCAPISM_GAME_OVER,
    KCT_ESCAPISM_COMPLETE
} kct_guition_escapism_phase;

typedef struct
{
    int x;
    int y;
    int width;
    int height;
} kct_guition_escapism_rectangle;

/// @brief Caller-owned state, using pixels and seconds for physical quantities.
typedef struct
{
    uint8_t bricks[KCT_ESCAPISM_ROWS][KCT_ESCAPISM_COLUMNS];
    kct_guition_escapism_phase phase;
    unsigned int sector;
    unsigned int lives;
    unsigned int remaining;
    unsigned int initial_bricks;
    unsigned int chain;
    unsigned int launch_count;
    uint32_t score;
    uint32_t best;
    float paddle_x;
    float target_x;
    float ball_x;
    float ball_y;
    float velocity_x;
    float velocity_y;
    uint64_t last_microseconds;
    uint32_t remainder_microseconds;
} kct_guition_escapism_game;

kct_guition_escapism_rectangle kct_guition_escapism_brick_rectangle(unsigned int row, unsigned int column);

const char *kct_guition_escapism_sector_name(unsigned int sector);

void kct_guition_escapism_initialize(kct_guition_escapism_game *game, uint64_t now);

/// @brief Launch, pause, resume, next sector or replay according to the phase.
void kct_guition_escapism_action(kct_guition_escapism_game *game, uint64_t now);

/// @brief Set a paddle target in playfield coordinates.
void kct_guition_escapism_steer(kct_guition_escapism_game *game, float x);

/// @brief Process fixed 5 ms steps, discarding excess catch-up after long stalls.
bool kct_guition_escapism_advance(kct_guition_escapism_game *game, uint64_t now);

#endif

// End of file.
