///
/// @file kct_guition_slalom_scene.h
///
/// @brief Define the slalom course, skier, controls and rendering functions.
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
    KCT_SLALOM_WIDTH = 480,
    KCT_SLALOM_HEIGHT = 272,
    KCT_SLALOM_TILE_WIDTH = 32,
    KCT_SLALOM_TILE_HEIGHT = 16,
    KCT_SLALOM_TILE_COLUMNS = KCT_SLALOM_WIDTH / KCT_SLALOM_TILE_WIDTH,
    KCT_SLALOM_TILE_ROWS = KCT_SLALOM_HEIGHT / KCT_SLALOM_TILE_HEIGHT,
    KCT_SLALOM_BUFFER_PIXELS = KCT_SLALOM_WIDTH * KCT_SLALOM_TILE_HEIGHT,
    KCT_SLALOM_LEVELS = 4,
    KCT_SLALOM_ERROR_PERCENT = 20,
    KCT_SLALOM_MAX_FLAGS = 160,
    KCT_SLALOM_MAX_CONTACTS = 5,
    KCT_SLALOM_SKIER_Y = 88,
    KCT_SLALOM_CONTROL_Y = 232,
    KCT_SLALOM_SLIDER_LEFT = 112,
    KCT_SLALOM_SLIDER_RIGHT = 368,
    KCT_SLALOM_SLIDER_CENTRE = 240,
    KCT_SLALOM_MUTE_X = 392,
    KCT_SLALOM_STEP_US = 5000,
    KCT_SLALOM_TICKS_PER_SECOND = 1000000 / KCT_SLALOM_STEP_US,
    KCT_SLALOM_FALL_TICKS = 130,
    KCT_SLALOM_FINISH_GAP_TICKS = 200,
    KCT_SLALOM_STEER_PIXELS_PER_SECOND = 600
};

typedef enum
{
    KCT_SLALOM_READY,
    KCT_SLALOM_PLAYING,
    KCT_SLALOM_LEVEL_COMPLETE,
    KCT_SLALOM_TIME_UP,
    KCT_SLALOM_FINISHED,
    KCT_SLALOM_TOO_MANY_ERRORS
} kct_guition_slalom_phase;

typedef enum
{
    KCT_SLALOM_SOUND_NONE,
    KCT_SLALOM_SOUND_TURN,
    KCT_SLALOM_SOUND_CHEER,
    KCT_SLALOM_SOUND_FALL,
    KCT_SLALOM_SOUND_FINISH
} kct_guition_slalom_sound;

typedef struct
{
    int x_start, y_start, x_end, y_end;
} kct_guition_slalom_rectangle;

typedef struct
{
    uint16_t x, y;
    uint8_t id;
} kct_guition_slalom_contact;

typedef struct
{
    uint16_t crossing_tick;
    int16_t x;
    int8_t side;
} kct_guition_slalom_flag;

typedef struct
{
    kct_guition_slalom_flag flags[KCT_SLALOM_MAX_FLAGS];
    uint32_t random_state;
    uint32_t remainder_us;
    unsigned level, flag_count, next_flag, clean, missed, falls;
    unsigned elapsed_ticks, course_ticks, limit_ticks, fall_ticks;
    unsigned finish_tick;
    unsigned turn_cooldown, cheer_cooldown;
    int skier_x_milli, slider;
    bool slider_active, contact_down, mute_down, muted, audio_available;
    uint8_t slider_id;
    kct_guition_slalom_phase phase;
    kct_guition_slalom_sound pending_sound;
    bool dirty_tiles[KCT_SLALOM_TILE_ROWS][KCT_SLALOM_TILE_COLUMNS];
} kct_guition_slalom_scene;

void kct_guition_slalom_scene_initialize(kct_guition_slalom_scene *scene);

void kct_guition_slalom_scene_set_audio_available(kct_guition_slalom_scene *scene, bool available);

void kct_guition_slalom_scene_touch_report(kct_guition_slalom_scene *scene, const kct_guition_slalom_contact *contacts,
    size_t count);

void kct_guition_slalom_scene_advance(kct_guition_slalom_scene *scene, uint64_t elapsed_us);

kct_guition_slalom_sound kct_guition_slalom_scene_take_sound(kct_guition_slalom_scene *scene);
/// @brief Copy the scene and consume pending dirty tiles. The caller must hold the scene lock.
void kct_guition_slalom_scene_snapshot(kct_guition_slalom_scene *scene, kct_guition_slalom_scene *snapshot);

bool kct_guition_slalom_scene_next_dirty(const kct_guition_slalom_scene *scene,
    kct_guition_slalom_rectangle *rectangle);

void kct_guition_slalom_scene_clear_dirty(kct_guition_slalom_scene *scene,
    const kct_guition_slalom_rectangle *rectangle);

bool kct_guition_slalom_scene_render(const kct_guition_slalom_scene *scene,
    const kct_guition_slalom_rectangle *rectangle, uint16_t *pixels, size_t capacity);

// End of file.
