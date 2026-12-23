/// @file kct_guition_starlink_blaster_art.h
/// @brief RGB565 canvas artwork.
/// License: GPL-3.0-or-later

#pragma once
#include "kct_guition_starlink_blaster_game.h"

void kct_star_sky(uint16_t *sky, int level);
void kct_star_render(uint16_t *pixels, const uint16_t *sky,
    const kct_guition_starlink_blaster_game *game);

// End of file.
