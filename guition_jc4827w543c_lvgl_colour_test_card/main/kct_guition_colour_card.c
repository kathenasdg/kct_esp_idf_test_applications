///
/// @file kct_guition_colour_card.c
///
/// @brief Draw deterministic native RGB565 display diagnostic patterns.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <string.h>

#include "kct_guition_colour_card.h"

static const uint16_t white = 0xffffu;
static const uint16_t bars[] =
{
    0xffffu, 0xffe0u, 0x07ffu, 0x07e0u, 0xf81fu, 0xf800u, 0x001fu, 0x0000u
};

/// @brief Convert an eight-bit grey level into a native RGB565 value.
static uint16_t kct_guition_colour_card_grey(unsigned int level)
{
    return (uint16_t)(((level >> 3u) << 11u) | ((level >> 2u) << 5u) | (level >> 3u));
}

/// @brief Draw all four detail panels together, leaving the three gutters untouched.
static void kct_guition_colour_card_detail(uint16_t *row, unsigned int y)
{
    const int dy = (int)y - KCT_COLOUR_CARD_DETAIL_HEIGHT / 2;
    const unsigned int pitch = KCT_COLOUR_CARD_DETAIL_PITCH;
    for(unsigned int x = 0; x < KCT_COLOUR_CARD_DETAIL_WIDTH; ++x)
    {
        const int dx = (int)x - KCT_COLOUR_CARD_DETAIL_WIDTH / 2;
        const int r = dx * dx + dy * dy;
        row[x] = ((x ^ y) & 1u) ? white : 0;
        row[pitch + x] = ((dy < 0 ? x : y) & 1u) ? white : 0;
        row[2 * pitch + x] = dx == 0 || dy == 0 || (r >= 156 && r <= 182) || (r >= 650 && r <= 702) ? white : 0;
        const unsigned int step = x / (KCT_COLOUR_CARD_DETAIL_WIDTH / 5u);
        row[3 * pitch + x] = kct_guition_colour_card_grey((dy < 0 ? 0u : 223u) + 8u * step);
    }
}

bool kct_guition_colour_card_render(uint16_t *pixels, size_t capacity, unsigned int first, unsigned int rows)
{
    if(!pixels || !rows || first >= KCT_COLOUR_CARD_HEIGHT || rows > KCT_COLOUR_CARD_HEIGHT - first ||
        rows > capacity / KCT_COLOUR_CARD_WIDTH)
    {
        return false;
    }

    // Reuse only the diagnostic span of the preceding row within this transfer.
    // Never copy LVGL text or read before the first row of a new buffer.
    const unsigned int width = KCT_COLOUR_CARD_WIDTH;
    const unsigned int content = KCT_COLOUR_CARD_CONTENT_WIDTH;
    for(unsigned int y = first; y < first + rows; ++y, pixels += width)
    {
        if(y == 0 || y == KCT_COLOUR_CARD_HEIGHT - 1)
        {
            memset(pixels, 0xff, width * sizeof(*pixels));
            continue;
        }
        const unsigned int edge = (y == KCT_COLOUR_CARD_HEIGHT / 2 - 1 || y == KCT_COLOUR_CARD_HEIGHT / 2) ? 5u : 1u;
        for(unsigned int i = 0; i < edge; ++i)
        {
            pixels[i] = pixels[width - 1 - i] = white;
        }
        if(y < 5 || y >= KCT_COLOUR_CARD_HEIGHT - 5)
        {
            pixels[width / 2 - 1] = pixels[width / 2] = white;
        }

        uint16_t *row = pixels + KCT_COLOUR_CARD_LEFT;
        if(y - KCT_COLOUR_CARD_DETAIL_Y < KCT_COLOUR_CARD_DETAIL_HEIGHT)
        {
            kct_guition_colour_card_detail(row, y - KCT_COLOUR_CARD_DETAIL_Y);
            continue;
        }

        // A band contains either constant-width steps or a masked grey ramp.
        static const struct
        {
            uint8_t start, height;
            uint16_t mask;
        } bands[] =
            {{KCT_COLOUR_CARD_BAR_Y, KCT_COLOUR_CARD_BAR_HEIGHT, 0},
                {KCT_COLOUR_CARD_GREY_Y, KCT_COLOUR_CARD_GREY_HEIGHT, 0},
                {KCT_COLOUR_CARD_RAMP_Y, KCT_COLOUR_CARD_RAMP_HEIGHT, 0xf800},
                {KCT_COLOUR_CARD_RAMP_Y + KCT_COLOUR_CARD_RAMP_HEIGHT, KCT_COLOUR_CARD_RAMP_HEIGHT, 0x07e0},
                {KCT_COLOUR_CARD_RAMP_Y + 2 * KCT_COLOUR_CARD_RAMP_HEIGHT, KCT_COLOUR_CARD_RAMP_HEIGHT, 0x001f},
                {KCT_COLOUR_CARD_RAMP_Y + 3 * KCT_COLOUR_CARD_RAMP_HEIGHT, KCT_COLOUR_CARD_RAMP_HEIGHT, 0xffff}};

        for(unsigned int i = 0; i < sizeof(bands) / sizeof(bands[0]); ++i)
        {
            if(y - bands[i].start >= bands[i].height)
                continue;
            const uint16_t mask = bands[i].mask;
            const unsigned int length = mask ? KCT_COLOUR_CARD_RAMP_WIDTH : content;
            if(mask)
                row = pixels + KCT_COLOUR_CARD_RAMP_X;
            if(y != first && y != bands[i].start)
            {
                memcpy(row, row - width, length * sizeof(*row));
                break;
            }
            for(unsigned int x = 0; x < length; ++x)
            {
                if(mask)
                {
                    const unsigned int level = x * 255u / (KCT_COLOUR_CARD_RAMP_WIDTH - 1u);
                    row[x] = kct_guition_colour_card_grey(level) & mask;
                }
                else
                {
                    row[x] = i == 0 ? bars[x / KCT_COLOUR_CARD_BAR_WIDTH] :
                                      kct_guition_colour_card_grey(x / (content / KCT_COLOUR_CARD_GREY_STEPS) * 17u);
                }
            }
            break;
        }
    }
    return true;
}

// End of file.
