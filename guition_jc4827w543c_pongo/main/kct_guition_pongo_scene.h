///
/// @file kct_guition_pongo_scene.h
///
/// @brief Define the Pongo game state, settings and public functions.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum
{
    KCT_PONGO_WIDTH = 480,
    KCT_PONGO_HEIGHT = 272,
    KCT_PONGO_TILE_WIDTH = 32,
    KCT_PONGO_TILE_HEIGHT = 16,
    KCT_PONGO_TILE_COLUMNS = KCT_PONGO_WIDTH / KCT_PONGO_TILE_WIDTH,
    KCT_PONGO_TILE_ROWS = KCT_PONGO_HEIGHT / KCT_PONGO_TILE_HEIGHT,
    KCT_PONGO_BUFFER_PIXELS = KCT_PONGO_WIDTH * KCT_PONGO_TILE_HEIGHT,
    KCT_PONGO_COURT_TOP = 40,
    KCT_PONGO_COURT_BOTTOM = 264,
    KCT_PONGO_PADDLE_WIDTH = 8,
    KCT_PONGO_PADDLE_HEIGHT = 44,
    KCT_PONGO_LEFT_X = 16,
    KCT_PONGO_RIGHT_X = 456,
    KCT_PONGO_BALL_RADIUS = 4,
    KCT_PONGO_WIN_SCORE = 5,
    KCT_PONGO_MUTE_X = 344,
    KCT_PONGO_MUTE_Y = 2,
    KCT_PONGO_MUTE_WIDTH = 64,
    KCT_PONGO_MUTE_HEIGHT = 34
};

typedef enum
{
    KCT_PONGO_READY,
    KCT_PONGO_SERVE,
    KCT_PONGO_PLAYING,
    KCT_PONGO_FINISHED
} kct_guition_pongo_phase;

typedef struct
{
    int x_start, y_start, x_end, y_end;
} kct_guition_pongo_rectangle;

typedef enum
{
    KCT_PONGO_SOUND_NONE,
    KCT_PONGO_SOUND_WALL,
    KCT_PONGO_SOUND_PADDLE,
    KCT_PONGO_SOUND_SCORE,
    KCT_PONGO_SOUND_WIN,
    KCT_PONGO_SOUND_LOSS
} kct_guition_pongo_sound;

typedef struct
{
    float player_y, cpu_y, target_y;
    float ball_x, ball_y, vx, vy;
    uint32_t remainder_us, serve_us;
    unsigned player_score, cpu_score, rally;
    int serve_direction;
    kct_guition_pongo_phase phase;
    bool touch_pressed, mute_touch, muted, audio_available;
    kct_guition_pongo_sound pending_sound;
    bool dirty_tiles[KCT_PONGO_TILE_ROWS][KCT_PONGO_TILE_COLUMNS];
} kct_guition_pongo_scene;

void kct_guition_pongo_scene_initialize(kct_guition_pongo_scene *scene);

void kct_guition_pongo_scene_touch(kct_guition_pongo_scene *scene, bool pressed, uint16_t x_position,
    uint16_t y_position);

void kct_guition_pongo_scene_set_audio_available(kct_guition_pongo_scene *scene, bool available);

kct_guition_pongo_sound kct_guition_pongo_scene_take_sound(kct_guition_pongo_scene *scene);

void kct_guition_pongo_scene_advance(kct_guition_pongo_scene *scene, uint64_t elapsed_us);

bool kct_guition_pongo_scene_next_dirty(const kct_guition_pongo_scene *scene, kct_guition_pongo_rectangle *rectangle);

void kct_guition_pongo_scene_clear_dirty(kct_guition_pongo_scene *scene, const kct_guition_pongo_rectangle *rectangle);

bool kct_guition_pongo_scene_render(const kct_guition_pongo_scene *scene, const kct_guition_pongo_rectangle *rectangle,
    uint16_t *pixels, size_t capacity);

// End of file.
