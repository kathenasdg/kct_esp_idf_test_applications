///
/// @file kct_guition_witch_scene.h
///
/// @brief Hardware-independent witch pumpkin blast game model.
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
    KCT_WITCH_WIDTH = 480,
    KCT_WITCH_HEIGHT = 272,
    KCT_WITCH_SHOTS = 3,
    KCT_WITCH_TARGETS = 8,
    KCT_WITCH_TARGET_RADIUS = 14,
    KCT_WITCH_BOLT_RADIUS = 6,
    KCT_WITCH_TARGET_FIRST_X = 44,
    KCT_WITCH_TARGET_SPACING = 56,
    KCT_WITCH_BOLT_X = 240,
    KCT_WITCH_BOLT_Y = 199,
    KCT_WITCH_TARGET_Y = 90,
    KCT_WITCH_AIM_RADIUS = 52
};

typedef enum
{
    KCT_WITCH_READY,
    KCT_WITCH_CHARGING,
    KCT_WITCH_FLIGHT,
    KCT_WITCH_RESULT,
    KCT_WITCH_FINISHED
} kct_guition_witch_phase;

typedef enum
{
    KCT_WITCH_PENDING,
    KCT_WITCH_HIT,
    KCT_WITCH_WEAK,
    KCT_WITCH_MISS,
    KCT_WITCH_SHORT
} kct_guition_witch_outcome;

/// @brief Half-open rectangle; the right and bottom edges are exclusive.
typedef struct
{
    int x_start;
    int y_start;
    int x_end;
    int y_end;
} kct_guition_witch_rectangle;

/// @brief All round state is caller-owned; no heap allocation is needed.
typedef struct
{
    kct_guition_witch_phase phase;
    kct_guition_witch_outcome outcome;
    kct_guition_witch_outcome shots[KCT_WITCH_SHOTS];
    bool destroyed[KCT_WITCH_TARGETS];
    int target_positions[KCT_WITCH_TARGETS];
    unsigned int score;
    unsigned int attempts;
    unsigned int power;
    int aim_x;
    int aim_y;
    int bolt_x;
    int bolt_y;
    int target_x;
    int target_y;
    int hit_target;
    int hit_target_x;
    kct_guition_witch_outcome planned_outcome;
    uint64_t phase_microseconds;
    uint64_t flight_microseconds;
    uint64_t now_microseconds;
    uint32_t cast_events;
    uint32_t hit_events;
    bool touch_pressed;
    bool aim_drag;
} kct_guition_witch_scene;

void kct_guition_witch_scene_initialize(kct_guition_witch_scene *scene,
    uint64_t now_microseconds);

void kct_guition_witch_scene_touch(kct_guition_witch_scene *scene,
    bool pressed, uint16_t x_position, uint16_t y_position, uint64_t now_microseconds);

bool kct_guition_witch_scene_advance(kct_guition_witch_scene *scene,
    uint64_t now_microseconds);

int kct_guition_witch_explosion_frame(const kct_guition_witch_scene *scene);
bool kct_guition_witch_charge_rising(const kct_guition_witch_scene *scene);

// End of file.
