///
/// @file kct_guition_colour_card.h
///
/// @brief Pixel-accurate RGB565 test card for a 480 x 272 display.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/// @brief Shared layout for the pixel generator and LVGL labels.
enum
{
    KCT_COLOUR_CARD_WIDTH = 480,
    KCT_COLOUR_CARD_HEIGHT = 272,
    KCT_COLOUR_CARD_PIXELS = KCT_COLOUR_CARD_WIDTH * KCT_COLOUR_CARD_HEIGHT,
    KCT_COLOUR_CARD_LEFT = 8,
    KCT_COLOUR_CARD_CONTENT_WIDTH = 464,
    KCT_COLOUR_CARD_BAR_COUNT = 8,
    KCT_COLOUR_CARD_BAR_WIDTH = 58,
    KCT_COLOUR_CARD_BAR_Y = 27,
    KCT_COLOUR_CARD_BAR_HEIGHT = 64,
    KCT_COLOUR_CARD_GREY_Y = 106,
    KCT_COLOUR_CARD_GREY_HEIGHT = 22,
    KCT_COLOUR_CARD_GREY_STEPS = 16,
    KCT_COLOUR_CARD_RAMP_X = 48,
    KCT_COLOUR_CARD_RAMP_Y = 130,
    KCT_COLOUR_CARD_RAMP_HEIGHT = 13,
    KCT_COLOUR_CARD_RAMP_WIDTH = 424,
    KCT_COLOUR_CARD_DETAIL_Y = 188,
    KCT_COLOUR_CARD_DETAIL_WIDTH = 110,
    KCT_COLOUR_CARD_DETAIL_HEIGHT = 64,
    KCT_COLOUR_CARD_DETAIL_PITCH = 118
};

/// @brief Generate a complete native RGB565 test card, without scaling or external assets.
/// @param pixels Caller-owned buffer of at least KCT_COLOUR_CARD_PIXELS uint16_t values.
/// @param capacity Capacity in pixels, not bytes.
/// @return True on success; false for a null or undersized buffer.
bool kct_guition_colour_card_render(uint16_t *pixels, size_t capacity);

// End of file.
