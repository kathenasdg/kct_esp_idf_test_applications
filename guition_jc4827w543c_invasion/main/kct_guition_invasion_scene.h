///
/// @file kct_guition_invasion_scene.h
///
/// @brief Define the Invasion game state, settings and public functions.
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
    KCT_INVASION_WIDTH = 480,
    KCT_INVASION_HEIGHT = 272,
    KCT_INVASION_TILE_WIDTH = 32,
    KCT_INVASION_TILE_HEIGHT = 16,
    KCT_INVASION_TILE_COLUMNS = KCT_INVASION_WIDTH / KCT_INVASION_TILE_WIDTH,
    KCT_INVASION_TILE_ROWS = KCT_INVASION_HEIGHT / KCT_INVASION_TILE_HEIGHT,
    KCT_INVASION_BUFFER_PIXELS = KCT_INVASION_WIDTH * KCT_INVASION_TILE_HEIGHT,
    KCT_INVASION_HUD_HEIGHT = 32,
    KCT_INVASION_ROWS = 4,
    KCT_INVASION_COLUMNS = 10,
    KCT_INVASION_ALIEN_WIDTH = 22,
    KCT_INVASION_ALIEN_HEIGHT = 16,
    KCT_INVASION_ALIEN_X_SPACING = 34,
    KCT_INVASION_ALIEN_Y_SPACING = 24,
    KCT_INVASION_FORMATION_START_Y = 60,
    KCT_INVASION_SHIP_WIDTH = 30,
    KCT_INVASION_SHIP_HEIGHT = 16,
    KCT_INVASION_SHIP_Y = 224,
    KCT_INVASION_LIVES = 5,
    KCT_INVASION_PLAYER_SHOTS = 3,
    KCT_INVASION_ENEMY_SHOTS = 5,
    KCT_INVASION_SHIELDS = 4,
    KCT_INVASION_SHIELD_ROWS = 4,
    KCT_INVASION_SHIELD_COLUMNS = 8,
    KCT_INVASION_SHIELD_CELL = 6,
    KCT_INVASION_SHIELD_Y = 188,
    KCT_INVASION_CONTROL_Y = 240,
    KCT_INVASION_FIRE_X = 4,
    KCT_INVASION_FIRE_Y = 242,
    KCT_INVASION_FIRE_WIDTH = 88,
    KCT_INVASION_FIRE_HEIGHT = 28,
    KCT_INVASION_FIRE_GUARD_PIXELS = 12,
    KCT_INVASION_LEFT_X = 320,
    KCT_INVASION_RIGHT_X = 400,
    KCT_INVASION_MOVE_Y = 242,
    KCT_INVASION_MOVE_WIDTH = 76,
    KCT_INVASION_MOVE_HEIGHT = 28,
    KCT_INVASION_MOVE_GUARD_PIXELS = 12,
    KCT_INVASION_MAX_CONTACTS = 5,
    KCT_INVASION_MUTE_X = 402,
    KCT_INVASION_MUTE_Y = 2,
    KCT_INVASION_MUTE_WIDTH = 74,
    KCT_INVASION_MUTE_HEIGHT = 28
};

typedef enum
{
    KCT_INVASION_READY,
    KCT_INVASION_PLAYING,
    KCT_INVASION_NEXT_WAVE,
    KCT_INVASION_GAME_OVER,
    KCT_INVASION_BARRIER_WAVE
} kct_guition_invasion_phase;

typedef struct
{
    int x_start;
    int y_start;
    int x_end;
    int y_end;
} kct_guition_invasion_rectangle;

typedef struct
{
    int x;
    int y;
    bool active;
} kct_guition_invasion_shot;

typedef struct
{
    uint16_t x;
    uint16_t y;
    uint8_t id;
} kct_guition_invasion_contact;

typedef enum
{
    KCT_INVASION_TOUCH_IGNORE,
    KCT_INVASION_TOUCH_MOVE,
    KCT_INVASION_TOUCH_FIRE,
    KCT_INVASION_TOUCH_MUTE,
    KCT_INVASION_TOUCH_LEFT,
    KCT_INVASION_TOUCH_RIGHT
} kct_guition_invasion_touch_role;

typedef struct
{
    uint8_t id;
    kct_guition_invasion_touch_role role;
} kct_guition_invasion_touch_state;

typedef enum
{
    KCT_INVASION_SOUND_NONE,
    KCT_INVASION_SOUND_MARCH,
    KCT_INVASION_SOUND_FIRE,
    KCT_INVASION_SOUND_HIT,
    KCT_INVASION_SOUND_BONUS,
    KCT_INVASION_SOUND_DAMAGE,
    KCT_INVASION_SOUND_WAVE,
    KCT_INVASION_SOUND_LOSS
} kct_guition_invasion_sound;

typedef struct
{
    int ship_x;
    int target_x;
    int formation_x;
    int formation_y;
    int direction;
    int saucer_x;
    bool aliens[KCT_INVASION_ROWS][KCT_INVASION_COLUMNS];
    uint8_t shields[KCT_INVASION_SHIELDS][KCT_INVASION_SHIELD_ROWS];
    kct_guition_invasion_shot player_shots[KCT_INVASION_PLAYER_SHOTS];
    kct_guition_invasion_shot enemy_shots[KCT_INVASION_ENEMY_SHOTS];
    uint32_t remainder_us;
    uint32_t random_state;
    uint32_t score;
    unsigned lives;
    unsigned wave;
    unsigned remaining;
    unsigned march_ticks;
    unsigned fire_ticks;
    unsigned enemy_ticks;
    unsigned shield_ticks;
    unsigned wave_ticks;
    unsigned saucer_ticks;
    kct_guition_invasion_phase phase;
    bool alternate_sprite;
    bool saucer_active;
    bool firing;
    bool left_held;
    bool right_held;
    bool muted;
    bool audio_available;
    kct_guition_invasion_touch_state contacts[KCT_INVASION_MAX_CONTACTS];
    size_t contact_count;
    kct_guition_invasion_sound pending_sound;
    bool dirty_tiles[KCT_INVASION_TILE_ROWS][KCT_INVASION_TILE_COLUMNS];
} kct_guition_invasion_scene;

void kct_guition_invasion_scene_initialize(kct_guition_invasion_scene *scene);

void kct_guition_invasion_scene_touch_report(kct_guition_invasion_scene *scene,
    const kct_guition_invasion_contact *contacts, size_t count);

void kct_guition_invasion_scene_set_audio_available(kct_guition_invasion_scene *scene, bool available);

kct_guition_invasion_sound kct_guition_invasion_scene_take_sound(kct_guition_invasion_scene *scene);

void kct_guition_invasion_scene_advance(kct_guition_invasion_scene *scene, uint64_t elapsed_us);

bool kct_guition_invasion_scene_next_dirty(const kct_guition_invasion_scene *scene,
    kct_guition_invasion_rectangle *rectangle);

void kct_guition_invasion_scene_clear_dirty(kct_guition_invasion_scene *scene,
    const kct_guition_invasion_rectangle *rectangle);

bool kct_guition_invasion_scene_render(const kct_guition_invasion_scene *scene,
    const kct_guition_invasion_rectangle *rectangle, uint16_t *pixels, size_t capacity);

// End of file.
