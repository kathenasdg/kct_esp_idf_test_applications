/// @file kct_guition_starlink_blaster_game.h
/// @brief Fixed-step orbital cleanup simulation.
/// License: GPL-3.0-or-later

#pragma once

#include <stdint.h>
#include <stdbool.h>

enum
{
    KCT_STAR_WIDTH = 480, KCT_STAR_HEIGHT = 240, KCT_STAR_PIXELS = 480 * 240,
    KCT_STAR_TARGETS = 7, KCT_STAR_BOLTS = 12, KCT_STAR_BURSTS = 8,
    KCT_STAR_LEVELS = 5,
    KCT_STAR_LEFT = 1, KCT_STAR_RIGHT = 2, KCT_STAR_FORWARD = 4,
    KCT_STAR_REVERSE = 8, KCT_STAR_FIRE = 16,
    KCT_STAR_X_MIN = 64, KCT_STAR_X_MAX = 416, KCT_STAR_Y_MAX = 184
};

typedef enum
{
    KCT_STAR_TITLE, KCT_STAR_PLAY, KCT_STAR_PAUSE, KCT_STAR_CLEAR,
    KCT_STAR_LOST, KCT_STAR_WON
} kct_star_phase;

typedef struct
{
    float x, y, vx, vy;
    int life;
} kct_star_body;

typedef struct
{
    const char *name;
    int quota, speed, interval, capacity;
    uint32_t colour;
} kct_star_sector;

typedef struct
{
    kct_star_phase phase;
    int level, cleared, score, shields, cooldown, protection, spawn, burst_index;
    uint32_t seed, tick;
    float dx, dy;
    unsigned controls;
    uint32_t shots, impacts, arrivals;
    bool firing;
    kct_star_body ship;
    kct_star_body satellites[KCT_STAR_TARGETS];
    kct_star_body bolts[KCT_STAR_BOLTS];
    kct_star_body bursts[KCT_STAR_BURSTS];
} kct_guition_starlink_blaster_game;

extern const kct_star_sector kct_star_sectors[KCT_STAR_LEVELS];

typedef struct
{
    int x, y, width, height;
    unsigned mask;
    const char *caption;
} kct_star_control;

enum { KCT_STAR_BUTTONS = 5 };
extern const kct_star_control kct_star_buttons[KCT_STAR_BUTTONS];
unsigned kct_star_contact(int x, int y);
void kct_star_action(kct_guition_starlink_blaster_game *game);
void kct_star_step(kct_guition_starlink_blaster_game *game, unsigned controls);

// End of file.
