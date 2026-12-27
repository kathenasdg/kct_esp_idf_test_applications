///
/// @file kct_guition_football_scene.h
///
/// @brief Football positions, velocities and collisions.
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
    KCT_FOOTBALL_WIDTH = 480,
    KCT_FOOTBALL_HEIGHT = 272,
    KCT_FOOTBALL_DIAMETER = 32,
    KCT_FOOTBALL_RADIUS = KCT_FOOTBALL_DIAMETER / 2,
    KCT_FOOTBALL_MAX_COUNT = 32,
    KCT_FOOTBALL_POSITION_SCALE = 1000000
};

/// @brief Centre in millionths of a pixel; velocity in pixels per second.
typedef struct
{
    int32_t x_position, y_position;
    int32_t x_velocity, y_velocity;
} kct_guition_football;

/// @brief Caller-owned physics state, with no heap allocation.
typedef struct
{
    kct_guition_football footballs[KCT_FOOTBALL_MAX_COUNT];
    size_t football_count;
    uint32_t spawn_sequence;
} kct_guition_football_scene;

void kct_guition_football_scene_initialize(kct_guition_football_scene *scene);

bool kct_guition_football_scene_add(kct_guition_football_scene *scene);

bool kct_guition_football_scene_remove(kct_guition_football_scene *scene);

bool kct_guition_football_scene_advance(kct_guition_football_scene *scene, uint64_t elapsed_microseconds);

// End of file.
