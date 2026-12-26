///
/// @file kct_guition_penalty_scene.h
///
/// @brief Hardware-independent penalty shootout game and RGB565 renderer.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    KCT_PENALTY_WIDTH = 480,
    KCT_PENALTY_HEIGHT = 272,
    KCT_PENALTY_TILE_WIDTH = 32,
    KCT_PENALTY_TILE_HEIGHT = 16,
    KCT_PENALTY_TILE_COLUMNS = 15,
    KCT_PENALTY_TILE_ROWS = 17,
    KCT_PENALTY_BUFFER_PIXELS = KCT_PENALTY_WIDTH * KCT_PENALTY_TILE_HEIGHT,
    KCT_PENALTY_SHOTS = 5,
    KCT_PENALTY_PLAYERS = 2,
    KCT_PENALTY_BALL_X = 240,
    KCT_PENALTY_BALL_Y = 199,
    KCT_PENALTY_GOAL_Y = 67,
    KCT_PENALTY_AIM_RADIUS = 52
};

typedef enum {
    KCT_PENALTY_READY,
    KCT_PENALTY_CHARGING,
    KCT_PENALTY_FLIGHT,
    KCT_PENALTY_RESULT,
    KCT_PENALTY_FINISHED
} kct_guition_penalty_phase;

typedef enum {
    KCT_PENALTY_PENDING,
    KCT_PENALTY_GOAL,
    KCT_PENALTY_SAVED,
    KCT_PENALTY_WIDE,
    KCT_PENALTY_SHORT
} kct_guition_penalty_outcome;

/// @brief Half-open rectangle; the right and bottom edges are exclusive.
typedef struct {
    int x_start;
    int y_start;
    int x_end;
    int y_end;
} kct_guition_penalty_rectangle;

/// @brief All match state is caller-owned; no heap allocation is needed.
typedef struct {
    bool dirty_tiles[KCT_PENALTY_TILE_ROWS][KCT_PENALTY_TILE_COLUMNS];
    kct_guition_penalty_phase phase;
    kct_guition_penalty_outcome outcome;
    kct_guition_penalty_outcome shots[KCT_PENALTY_PLAYERS][KCT_PENALTY_SHOTS];
    unsigned int goals[KCT_PENALTY_PLAYERS];
    unsigned int attempts[KCT_PENALTY_PLAYERS];
    unsigned int player;
    unsigned int power;
    int aim_x;
    int aim_y;
    int ball_x;
    int ball_y;
    int target_x;
    int target_y;
    int keeper_x;
    int keeper_start_x;
    uint64_t ready_microseconds;
    uint64_t phase_microseconds;
    uint64_t flight_microseconds;
    uint64_t now_microseconds;
    uint64_t fps_start_microseconds;
    uint32_t frames_completed;
    uint32_t frames_per_second;
    bool touch_pressed;
    bool aim_drag;
} kct_guition_penalty_scene;

void kct_guition_penalty_scene_initialize(kct_guition_penalty_scene *scene,
    uint64_t now_microseconds);
void kct_guition_penalty_scene_touch(kct_guition_penalty_scene *scene,
    bool pressed, uint16_t x_position, uint16_t y_position, uint64_t now_microseconds);
bool kct_guition_penalty_scene_advance(kct_guition_penalty_scene *scene,
    uint64_t now_microseconds);
void kct_guition_penalty_scene_frame_completed(kct_guition_penalty_scene *scene);
bool kct_guition_penalty_scene_update_fps(kct_guition_penalty_scene *scene,
    uint64_t now_microseconds);
bool kct_guition_penalty_scene_next_dirty(const kct_guition_penalty_scene *scene,
    kct_guition_penalty_rectangle *rectangle);
void kct_guition_penalty_scene_clear_dirty(kct_guition_penalty_scene *scene,
    const kct_guition_penalty_rectangle *rectangle);
bool kct_guition_penalty_scene_render(const kct_guition_penalty_scene *scene,
    const kct_guition_penalty_rectangle *rectangle, uint16_t *pixels,
    size_t pixel_capacity);

// End of file.
