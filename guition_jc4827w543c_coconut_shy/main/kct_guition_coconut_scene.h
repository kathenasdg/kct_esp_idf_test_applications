///
/// @file kct_guition_coconut_scene.h
///
/// @brief Hardware-independent coconut shy game and RGB565 renderer.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#pragma once

#include <stdbool.h>
#include <stdint.h>

enum
{
    KCT_COCONUT_WIDTH = 480,
    KCT_COCONUT_HEIGHT = 272,
    KCT_COCONUT_TILE_WIDTH = 32,
    KCT_COCONUT_TILE_HEIGHT = 16,
    KCT_COCONUT_TILE_COLUMNS = 15,
    KCT_COCONUT_TILE_ROWS = 17,
    KCT_COCONUT_BUFFER_PIXELS = KCT_COCONUT_WIDTH * KCT_COCONUT_TILE_HEIGHT,
    KCT_COCONUT_SHOTS = 3,
    KCT_COCONUT_TARGETS = 8,
    KCT_COCONUT_TARGET_RADIUS = 14,
    KCT_COCONUT_BALL_RADIUS = 6,
    KCT_COCONUT_TARGET_FIRST_X = 44,
    KCT_COCONUT_TARGET_SPACING = 56,
    KCT_COCONUT_BALL_X = 240,
    KCT_COCONUT_BALL_Y = 199,
    KCT_COCONUT_TARGET_Y = 90,
    KCT_COCONUT_AIM_RADIUS = 52
};

typedef enum
{
    KCT_COCONUT_READY,
    KCT_COCONUT_CHARGING,
    KCT_COCONUT_FLIGHT,
    KCT_COCONUT_RESULT,
    KCT_COCONUT_FINISHED
} kct_guition_coconut_phase;

typedef enum
{
    KCT_COCONUT_PENDING,
    KCT_COCONUT_HIT,
    KCT_COCONUT_WEAK,
    KCT_COCONUT_MISS,
    KCT_COCONUT_SHORT
} kct_guition_coconut_outcome;

/// @brief Half-open rectangle; the right and bottom edges are exclusive.
typedef struct
{
    int x_start;
    int y_start;
    int x_end;
    int y_end;
} kct_guition_coconut_rectangle;

/// @brief All round state is caller-owned; no heap allocation is needed.
typedef struct
{
    bool dirty_tiles[KCT_COCONUT_TILE_ROWS][KCT_COCONUT_TILE_COLUMNS];
    kct_guition_coconut_phase phase;
    kct_guition_coconut_outcome outcome;
    kct_guition_coconut_outcome shots[KCT_COCONUT_SHOTS];
    bool knocked_down[KCT_COCONUT_TARGETS];
    int target_positions[KCT_COCONUT_TARGETS];
    unsigned int score;
    unsigned int attempts;
    unsigned int power;
    int aim_x;
    int aim_y;
    int ball_x;
    int ball_y;
    int target_x;
    int target_y;
    int hit_target;
    int hit_target_x;
    int fall_offset;
    kct_guition_coconut_outcome planned_outcome;
    uint64_t phase_microseconds;
    uint64_t flight_microseconds;
    uint64_t now_microseconds;
    uint64_t fps_start_microseconds;
    uint32_t frames_completed;
    uint32_t frames_per_second;
    bool touch_pressed;
    bool aim_drag;
} kct_guition_coconut_scene;

void kct_guition_coconut_scene_initialize(kct_guition_coconut_scene *scene,
    uint64_t now_microseconds);

void kct_guition_coconut_scene_touch(kct_guition_coconut_scene *scene,
    bool pressed, uint16_t x_position, uint16_t y_position, uint64_t now_microseconds);

bool kct_guition_coconut_scene_advance(kct_guition_coconut_scene *scene,
    uint64_t now_microseconds);

void kct_guition_coconut_scene_frame_completed(kct_guition_coconut_scene *scene);

bool kct_guition_coconut_scene_update_fps(kct_guition_coconut_scene *scene,
    uint64_t now_microseconds);

bool kct_guition_coconut_scene_next_dirty(const kct_guition_coconut_scene *scene,
    kct_guition_coconut_rectangle *rectangle);

void kct_guition_coconut_scene_clear_dirty(kct_guition_coconut_scene *scene,
    const kct_guition_coconut_rectangle *rectangle);

bool kct_guition_coconut_scene_render(const kct_guition_coconut_scene *scene,
    const kct_guition_coconut_rectangle *rectangle, uint16_t *pixels, size_t pixel_capacity);

// End of file.
