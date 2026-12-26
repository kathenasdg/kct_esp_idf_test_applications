///
/// @file kct_guition_football_scene.h
///
/// @brief Hardware-independent football animation, collisions, touch controls and RGB565 rendering.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/// @brief Compile-time screen geometry, sprite size and resource limits.
enum
{
    KCT_FOOTBALL_WIDTH = 480,
    KCT_FOOTBALL_HEIGHT = 272,
    KCT_FOOTBALL_DIAMETER = 32,
    KCT_FOOTBALL_RADIUS = KCT_FOOTBALL_DIAMETER / 2,
    KCT_FOOTBALL_MAX_COUNT = 32,
    KCT_FOOTBALL_TILE_WIDTH = 32,
    KCT_FOOTBALL_TILE_HEIGHT = 16,
    KCT_FOOTBALL_TILE_COLUMNS = 15,
    KCT_FOOTBALL_TILE_ROWS = 17,
    KCT_FOOTBALL_BUFFER_PIXELS = KCT_FOOTBALL_WIDTH * KCT_FOOTBALL_TILE_HEIGHT,
    KCT_FOOTBALL_POSITION_SCALE = 1000000
};

/// @brief Fixed-point centre in millionths of a pixel; velocity in pixels per second.
typedef struct
{
    int32_t x_position;
    int32_t y_position;
    int32_t x_velocity;
    int32_t y_velocity;
} kct_guition_football;

/// @brief Half-open rectangle, with exclusive right and bottom edges.
typedef struct
{
    int x_start;
    int y_start;
    int x_end;
    int y_end;
} kct_guition_football_rectangle;

/// @brief Caller-owned scene state with no dynamic allocation.
typedef struct
{
    kct_guition_football footballs[KCT_FOOTBALL_MAX_COUNT];
    bool dirty_tiles[KCT_FOOTBALL_TILE_ROWS][KCT_FOOTBALL_TILE_COLUMNS];
    size_t football_count;
    uint32_t spawn_sequence;
    uint32_t frames_completed;
    uint32_t frames_per_second;
    uint64_t fps_start_microseconds;
    bool touch_pressed;
} kct_guition_football_scene;

void kct_guition_football_scene_initialize(kct_guition_football_scene *scene,
    uint64_t now_microseconds);

bool kct_guition_football_scene_add(kct_guition_football_scene *scene);

bool kct_guition_football_scene_remove(kct_guition_football_scene *scene);

void kct_guition_football_scene_touch(kct_guition_football_scene *scene,
    bool pressed, uint16_t x_position, uint16_t y_position);

bool kct_guition_football_scene_advance(kct_guition_football_scene *scene,
    uint64_t elapsed_microseconds);

void kct_guition_football_scene_frame_completed(kct_guition_football_scene *scene);

bool kct_guition_football_scene_update_fps(kct_guition_football_scene *scene,
    uint64_t now_microseconds);

bool kct_guition_football_scene_next_dirty(const kct_guition_football_scene *scene,
    kct_guition_football_rectangle *rectangle);

void kct_guition_football_scene_clear_dirty(kct_guition_football_scene *scene,
    const kct_guition_football_rectangle *rectangle);

bool kct_guition_football_scene_render(const kct_guition_football_scene *scene,
    const kct_guition_football_rectangle *rectangle, uint16_t *pixels, size_t pixel_capacity);

// End of file.
