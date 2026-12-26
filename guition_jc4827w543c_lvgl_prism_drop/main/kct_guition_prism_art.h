///
/// @file kct_guition_prism_art.h
///
/// @brief Native RGB565 artwork for the LVGL backdrop, board and preview.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#ifndef KCT_GUITION_PRISM_ART_H
#define KCT_GUITION_PRISM_ART_H

#include <stddef.h>
#include <stdint.h>

#include "kct_guition_prism_game.h"

enum
{
    KCT_PRISM_BACKGROUND_WIDTH = 480,
    KCT_PRISM_BACKGROUND_HEIGHT = 272,
    KCT_PRISM_BACKGROUND_PIXELS = KCT_PRISM_BACKGROUND_WIDTH * KCT_PRISM_BACKGROUND_HEIGHT,
    KCT_PRISM_ART_WIDTH = 160,
    KCT_PRISM_ART_HEIGHT = 192,
    KCT_PRISM_ART_PIXELS = KCT_PRISM_ART_WIDTH * KCT_PRISM_ART_HEIGHT,
    KCT_PRISM_PREVIEW_WIDTH = 128,
    KCT_PRISM_PREVIEW_HEIGHT = 64,
    KCT_PRISM_PREVIEW_PIXELS = KCT_PRISM_PREVIEW_WIDTH * KCT_PRISM_PREVIEW_HEIGHT,
    KCT_PRISM_FIELD_X = 8,
    KCT_PRISM_FIELD_Y = 6
};

/// @brief Blend two RGB888 colours using an alpha in the range 0 to 255.
uint32_t kct_guition_prism_mix(uint32_t a, uint32_t b, unsigned int alpha);

/// @brief Generate the full-screen static, multicolour backdrop in host-order RGB565.
bool kct_guition_prism_draw_background(uint16_t *pixels, size_t capacity);

/// @brief Paint packed, host-order RGB565 pixels; reject undersized buffers.
bool kct_guition_prism_draw_board(uint16_t *pixels, size_t capacity, const kct_guition_prism_game *game);

bool kct_guition_prism_draw_preview(uint16_t *pixels, size_t capacity, const kct_guition_prism_game *game);

#endif

// End of file.
