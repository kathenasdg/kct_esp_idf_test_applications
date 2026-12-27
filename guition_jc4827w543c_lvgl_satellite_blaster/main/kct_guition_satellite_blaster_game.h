///
/// @file kct_guition_satellite_blaster_game.h
///
/// @brief Fixed-step orbital cleanup simulation.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#pragma once

#include <stdint.h>
#include <stdbool.h>

enum
{
    KCT_SATELLITE_WIDTH = 480,
    KCT_SATELLITE_HEIGHT = 240,
    KCT_SATELLITE_PIXELS = 480 * 240,
    KCT_SATELLITE_TARGETS = 7,
    KCT_SATELLITE_BOLTS = 12,
    KCT_SATELLITE_BURSTS = 8,
    KCT_SATELLITE_LEVELS = 5,
    KCT_SATELLITE_LEFT = 1,
    KCT_SATELLITE_RIGHT = 2,
    KCT_SATELLITE_FORWARD = 4,
    KCT_SATELLITE_REVERSE = 8,
    KCT_SATELLITE_FIRE = 16,
    KCT_SATELLITE_X_MIN = 64,
    KCT_SATELLITE_X_MAX = 416,
    KCT_SATELLITE_Y_MAX = 184
};

typedef enum
{
    KCT_SATELLITE_TITLE,
    KCT_SATELLITE_PLAY,
    KCT_SATELLITE_PAUSE,
    KCT_SATELLITE_CLEAR,
    KCT_SATELLITE_LOST,
    KCT_SATELLITE_WON
} kct_satellite_phase;

typedef struct
{
    float x, y, vx, vy;
    int life;
} kct_satellite_body;

typedef struct
{
    const char *name;
    int quota, speed, interval, capacity;
    uint32_t colour;
} kct_satellite_sector;

typedef struct
{
    kct_satellite_phase phase;
    int level, cleared, score, shields, cooldown, protection, spawn, burst_index;
    uint32_t seed, tick;
    float dx, dy;
    unsigned controls;
    uint32_t shots, impacts, arrivals;
    bool firing;
    kct_satellite_body ship;
    kct_satellite_body satellites[KCT_SATELLITE_TARGETS];
    kct_satellite_body bolts[KCT_SATELLITE_BOLTS];
    kct_satellite_body bursts[KCT_SATELLITE_BURSTS];
} kct_guition_satellite_blaster_game;

extern const kct_satellite_sector kct_satellite_sectors[KCT_SATELLITE_LEVELS];

typedef struct
{
    int x, y, width, height;
    unsigned mask;
    const char *caption;
} kct_satellite_control;

enum
{
    KCT_SATELLITE_BUTTONS = 5
};

extern const kct_satellite_control kct_satellite_buttons[KCT_SATELLITE_BUTTONS];
unsigned kct_satellite_contact(int x, int y);

void kct_satellite_action(kct_guition_satellite_blaster_game *game);

void kct_satellite_step(kct_guition_satellite_blaster_game *game, unsigned controls);

// End of file.
