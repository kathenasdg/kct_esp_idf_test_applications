///
/// @file kct_guition_escapism_art.c
///
/// @brief Procedural nebula, stars and sector accent palette.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include "kct_guition_escapism_art.h"

static const uint32_t rainbow[] =
{
    0xff7388u, 0xff9b64u, 0xffcc65u, 0xe5ec78u,
    0x8eea7cu, 0x52dfaeu, 0x4de1dfu, 0x60c5ffu,
    0x719affu, 0xa78affu, 0xe583f4u, 0xff85c5u
};

uint32_t kct_guition_escapism_mix(uint32_t first, uint32_t second, unsigned int strength)
{
    if(strength > 255u)
    {
        strength = 255u;
    }
    const unsigned int inverse = 255u - strength;
    const unsigned int red = (((first >> 16u) & 255u) * inverse +
        ((second >> 16u) & 255u) * strength) / 255u;
    const unsigned int green = (((first >> 8u) & 255u) * inverse +
        ((second >> 8u) & 255u) * strength) / 255u;
    const unsigned int blue = ((first & 255u) * inverse + (second & 255u) * strength) / 255u;
    return (red << 16u) | (green << 8u) | blue;
}

uint32_t kct_guition_escapism_brick_colour(unsigned int sector, unsigned int row, unsigned int column)
{
    const size_t length = sizeof(rainbow) / sizeof(rainbow[0]);
    return rainbow[((sector - 1u) * 3u + row * 2u + column / 2u) % length];
}

static uint16_t kct_guition_escapism_rgb565(uint32_t colour)
{
    return (uint16_t)(((colour >> 8u) & 0xf800u) |
        ((colour >> 5u) & 0x07e0u) | ((colour >> 3u) & 0x001fu));
}

static void kct_guition_escapism_pixel(uint16_t *pixels, int x, int y, uint32_t colour)
{
    if(x >= 0 && x < KCT_ESCAPISM_WIDTH && y >= 0 && y < KCT_ESCAPISM_HEIGHT)
    {
        pixels[(size_t)y * KCT_ESCAPISM_WIDTH + (size_t)x] = kct_guition_escapism_rgb565(colour);
    }
}

static unsigned int kct_guition_escapism_glow(int x, int y, int centre_x, int centre_y, int radius)
{
    const int dx = x - centre_x;
    const int dy = y - centre_y;
    const int distance = dx * dx + dy * dy;
    const int radius_squared = radius * radius;
    return distance < radius_squared ? (unsigned int)((radius_squared - distance) * 155 / radius_squared) : 0u;
}

bool kct_guition_escapism_draw_background(uint16_t *pixels, size_t capacity, unsigned int sector)
{
    if(pixels == NULL || capacity < KCT_ESCAPISM_ART_PIXELS || sector < 1u ||
        sector > KCT_ESCAPISM_SECTORS)
    {
        return false;
    }

    static const uint32_t nebula[KCT_ESCAPISM_SECTORS][2] =
    {
        {0x432a65u, 0x126071u}, {0x1e4e63u, 0x3b256fu},
        {0x5b3158u, 0x184b73u}, {0x573365u, 0x214b5bu}
    };
    for(int y = 0; y < KCT_ESCAPISM_HEIGHT; ++y)
    {
        const uint32_t base = kct_guition_escapism_mix(0x17132eu, 0x080e20u,
            (unsigned int)(y * 255 / (KCT_ESCAPISM_HEIGHT - 1)));
        for(int x = 0; x < KCT_ESCAPISM_WIDTH; ++x)
        {
            // Low-contrast nebula illumination with two different hues per sector.
            uint32_t colour = kct_guition_escapism_mix(base, nebula[sector - 1u][0],
                kct_guition_escapism_glow(x, y, 63, 77, 175));
            colour = kct_guition_escapism_mix(colour, nebula[sector - 1u][1],
                kct_guition_escapism_glow(x, y, 381, 96, 168));
            if(y > 129 && (y == 142 || y == 161) && x > 11 && x < KCT_ESCAPISM_WIDTH - 12)
            {
                colour = kct_guition_escapism_mix(colour, 0x435678u, 30u);
            }
            if(x == 0 || x == KCT_ESCAPISM_WIDTH - 1 || y == 0 || y == KCT_ESCAPISM_HEIGHT - 1)
            {
                colour = 0x526688u;
            }
            else if(x == 1 || x == KCT_ESCAPISM_WIDTH - 2 || y == 1 || y == KCT_ESCAPISM_HEIGHT - 2)
            {
                colour = 0x142038u;
            }
            pixels[(size_t)y * KCT_ESCAPISM_WIDTH + (size_t)x] = kct_guition_escapism_rgb565(colour);
        }
    }

    // Deterministic stars are original artwork, not gameplay random state.
    uint32_t rng = 0x4a1e392du ^ (uint32_t)(sector * 0x1357u);
    for(unsigned int index = 0u; index < 93u; ++index)
    {
        rng = rng * 1664525u + 1013904223u;
        const int x = 8 + (int)((rng >> 12u) % (KCT_ESCAPISM_WIDTH - 16u));
        rng = rng * 1664525u + 1013904223u;
        const int y = 18 + (int)((rng >> 12u) % (KCT_ESCAPISM_HEIGHT - 26u));
        const uint32_t colour = index % 11u == 0u ? 0x99b8deu : index % 3u == 0u ?
            0x67748fu : 0x334660u;
        kct_guition_escapism_pixel(pixels, x, y, colour);
        if(index % 11u == 0u)
        {
            kct_guition_escapism_pixel(pixels, x - 1, y, 0x50637du);
            kct_guition_escapism_pixel(pixels, x + 1, y, 0x50637du);
            kct_guition_escapism_pixel(pixels, x, y - 1, 0x50637du);
            kct_guition_escapism_pixel(pixels, x, y + 1, 0x50637du);
        }
    }

    // Side markings hint at a luminous arcade cabinet without using any
    // external assets or adding per-frame canvas work.
    for(int y = 22; y < KCT_ESCAPISM_HEIGHT - 12; ++y)
    {
        if((y / 9) % 2 == 0)
        {
            kct_guition_escapism_pixel(pixels, 4, y, 0x5ca9bdu);
            kct_guition_escapism_pixel(pixels, KCT_ESCAPISM_WIDTH - 5, y, 0x9c79b7u);
        }
    }
    return true;
}

// End of file.
