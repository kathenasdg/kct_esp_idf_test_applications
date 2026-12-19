///
/// @file kct_guition_colour_card.c
///
/// @brief Draw deterministic native RGB565 display diagnostic patterns.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include "kct_guition_colour_card.h"

static const uint16_t white = 0xffffu;
static const uint16_t black = 0x0000u;
static const uint16_t background = 0x10a2u;
static const uint16_t bars[] =
{
    0xffffu, 0xffe0u, 0x07ffu, 0x07e0u, 0xf81fu, 0xf800u, 0x001fu, 0x0000u
};

/// @brief Convert an eight-bit grey level into a native RGB565 value.
static uint16_t kct_guition_colour_card_grey(unsigned int level)
{
    return (uint16_t)(((level >> 3u) << 11u) | ((level >> 2u) << 5u) | (level >> 3u));
}

/// @brief Return one pixel of a bottom-row diagnostic pattern.
static uint16_t kct_guition_colour_card_detail(unsigned int panel, unsigned int x, unsigned int y)
{
    if(panel == 0u)
    {
        // A one-pixel checkerboard exposes scaling, interpolation, and dropped pixels.
        return ((x ^ y) & 1u) != 0u ? white : black;
    }
    if(panel == 1u)
    {
        // Vertical lines above, horizontal lines below.
        return ((y < KCT_COLOUR_CARD_DETAIL_HEIGHT / 2u ? x : y) & 1u) != 0u ? white : black;
    }
    if(panel == 2u)
    {
        // Integer-pixel square crosshair and two circular outlines for aspect-ratio checks.
        const int dx = (int)x - KCT_COLOUR_CARD_DETAIL_WIDTH / 2;
        const int dy = (int)y - KCT_COLOUR_CARD_DETAIL_HEIGHT / 2;
        const int radius_squared = dx * dx + dy * dy;
        if(dx == 0 || dy == 0 ||
            (radius_squared >= 156 && radius_squared <= 182) ||
            (radius_squared >= 650 && radius_squared <= 702))
        {
            return white;
        }
        return black;
    }

    // Five near-black and near-white steps: visible detail at both ends of the scale.
    const unsigned int step = x / (KCT_COLOUR_CARD_DETAIL_WIDTH / 5u);
    const unsigned int level = y < KCT_COLOUR_CARD_DETAIL_HEIGHT / 2u ?
        step * 8u : 223u + step * 8u;
    return kct_guition_colour_card_grey(level);
}

/// @brief Return the unscaled pixel for a screen coordinate.
static uint16_t kct_guition_colour_card_pixel(unsigned int x, unsigned int y)
{
    // Physical edge and midpoint markers reveal missing rows or columns.
    if(x == 0u || x == KCT_COLOUR_CARD_WIDTH - 1u ||
        y == 0u || y == KCT_COLOUR_CARD_HEIGHT - 1u)
    {
        return white;
    }
    if(((x == KCT_COLOUR_CARD_WIDTH / 2u - 1u || x == KCT_COLOUR_CARD_WIDTH / 2u) &&
        (y < 5u || y >= KCT_COLOUR_CARD_HEIGHT - 5u)) ||
        ((y == KCT_COLOUR_CARD_HEIGHT / 2u - 1u || y == KCT_COLOUR_CARD_HEIGHT / 2u) &&
        (x < 5u || x >= KCT_COLOUR_CARD_WIDTH - 5u)))
    {
        return white;
    }

    if(x >= KCT_COLOUR_CARD_LEFT && x < KCT_COLOUR_CARD_LEFT + KCT_COLOUR_CARD_CONTENT_WIDTH)
    {
        const unsigned int column = x - KCT_COLOUR_CARD_LEFT;
        if(y >= KCT_COLOUR_CARD_BAR_Y && y < KCT_COLOUR_CARD_BAR_Y + KCT_COLOUR_CARD_BAR_HEIGHT)
        {
            return bars[column / KCT_COLOUR_CARD_BAR_WIDTH];
        }
        if(y >= KCT_COLOUR_CARD_GREY_Y && y < KCT_COLOUR_CARD_GREY_Y + KCT_COLOUR_CARD_GREY_HEIGHT)
        {
            const unsigned int step = column / (KCT_COLOUR_CARD_CONTENT_WIDTH / KCT_COLOUR_CARD_GREY_STEPS);
            return kct_guition_colour_card_grey(step * 17u);
        }
        if(x >= KCT_COLOUR_CARD_RAMP_X && y >= KCT_COLOUR_CARD_RAMP_Y &&
            y < KCT_COLOUR_CARD_RAMP_Y + 4u * KCT_COLOUR_CARD_RAMP_HEIGHT)
        {
            const unsigned int level = (x - KCT_COLOUR_CARD_RAMP_X) * 255u /
                (KCT_COLOUR_CARD_RAMP_WIDTH - 1u);
            switch((y - KCT_COLOUR_CARD_RAMP_Y) / KCT_COLOUR_CARD_RAMP_HEIGHT)
            {
                case 0u:
                    return (uint16_t)((level >> 3u) << 11u);
                case 1u:
                    return (uint16_t)((level >> 2u) << 5u);
                case 2u:
                    return (uint16_t)(level >> 3u);
                default:
                    return kct_guition_colour_card_grey(level);
            }
        }
        if(y >= KCT_COLOUR_CARD_DETAIL_Y && y < KCT_COLOUR_CARD_DETAIL_Y + KCT_COLOUR_CARD_DETAIL_HEIGHT)
        {
            const unsigned int local_x = column % KCT_COLOUR_CARD_DETAIL_PITCH;
            if(local_x < KCT_COLOUR_CARD_DETAIL_WIDTH)
            {
                return kct_guition_colour_card_detail(column / KCT_COLOUR_CARD_DETAIL_PITCH,
                    local_x, y - KCT_COLOUR_CARD_DETAIL_Y);
            }
        }
    }

    return background;
}

bool kct_guition_colour_card_render(uint16_t *pixels, size_t capacity)
{
    if(pixels == NULL || capacity < KCT_COLOUR_CARD_PIXELS)
    {
        return false;
    }

    for(unsigned int y = 0u; y < KCT_COLOUR_CARD_HEIGHT; y++)
    {
        for(unsigned int x = 0u; x < KCT_COLOUR_CARD_WIDTH; x++)
        {
            pixels[(size_t)y * KCT_COLOUR_CARD_WIDTH + x] = kct_guition_colour_card_pixel(x, y);
        }
    }

    return true;
}

// End of file.
