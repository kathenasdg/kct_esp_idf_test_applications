///
/// @file kct_guition_satellite_blaster_art.h
///
/// @brief Render the Satellite Blaster sky and game scene into RGB565 pixel buffers.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#pragma once

#include "kct_guition_satellite_blaster_game.h"

void kct_satellite_sky(uint16_t *sky, int level);

void kct_satellite_render(uint16_t *pixels, const uint16_t *sky, const kct_guition_satellite_blaster_game *game);

// End of file.
