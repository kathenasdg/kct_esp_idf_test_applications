///
/// @file kct_guition_escapism_art.h
///
/// @brief Original RGB565 nebula art and arcade colour palette.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#ifndef KCT_GUITION_ESCAPISM_ART_H
#define KCT_GUITION_ESCAPISM_ART_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "kct_guition_escapism_game.h"

enum
{
    KCT_ESCAPISM_ART_PIXELS = KCT_ESCAPISM_WIDTH * KCT_ESCAPISM_HEIGHT
};

uint32_t kct_guition_escapism_mix(uint32_t first, uint32_t second, unsigned int strength);

uint32_t kct_guition_escapism_brick_colour(unsigned int sector, unsigned int row, unsigned int column);

/// @brief Paint a static packed RGB565 backdrop; reject insufficient storage.
bool kct_guition_escapism_draw_background(uint16_t *pixels, size_t capacity, unsigned int sector);

#endif

// End of file.
