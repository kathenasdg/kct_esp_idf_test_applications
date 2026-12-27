///
/// @file kct_guition_satellite_blaster_art.c
///
/// @brief Original orbital scenery, solar arrays and rotating interceptor.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <math.h>
#include <string.h>

#include "kct_guition_satellite_blaster_art.h"

static uint16_t kct_satellite_rgb(uint32_t c)
{
    return (uint16_t)(((c >> 8) & 0xf800u) | ((c >> 5) & 0x07e0u) | ((c >> 3) & 31u));
}

static void kct_satellite_dot(uint16_t *pixels, int x, int y, uint32_t c)
{
    if((unsigned)x < KCT_SATELLITE_WIDTH && (unsigned)y < KCT_SATELLITE_HEIGHT)
    {
        pixels[y * KCT_SATELLITE_WIDTH + x] = kct_satellite_rgb(c);
    }
}

static uint32_t kct_satellite_mix(uint32_t a, uint32_t b, unsigned amount)
{
    const unsigned inv = 256u - amount;
    return ((((a & 0xff00ffu) * inv + (b & 0xff00ffu) * amount) >> 8) & 0xff00ffu) |
        ((((a & 0x00ff00u) * inv + (b & 0x00ff00u) * amount) >> 8) & 0x00ff00u);
}

void kct_satellite_sky(uint16_t *sky, int level)
{
    const uint32_t tint = kct_satellite_sectors[level].colour;
    for(int x = 0; x < KCT_SATELLITE_WIDTH; ++x)
    {
        const int band = (int)(180 - x * 0.31f + 23 * sinf(x * 0.022f));
        for(int y = 0; y < KCT_SATELLITE_HEIGHT; ++y)
        {
            const int offset = y - band;
            const int dx = x - 431;
            const int dy = y - 207;
            const int r2 = dx * dx + dy * dy;
            const unsigned gas = 256000u / (1800u + (unsigned)(offset * offset));
            uint32_t c = kct_satellite_mix(0x050a20, 0x57297d, gas);
            c = kct_satellite_mix(c, tint, 180000u / (2700u + (unsigned)(r2 / 2)));
            if(r2 < 10200)
            {
                const unsigned rim = (unsigned)r2 * r2 / 410000u;
                const int stripe = (y * 3 + x + dx * dx / 160) & 63;
                c = kct_satellite_mix(stripe < 12 ? 0x171747 : 0x111136, tint,
                    (rim * (unsigned)(245 - dy - dx / 2)) / 440u);
                if(r2 > 9850)
                    c = kct_satellite_mix(c, tint, 105);
            }
            const int ring = (dx + 3 * dy) * (dx + 3 * dy) / 5 + dx * dx / 13;
            if((r2 > 10200 || dx + 3 * dy > 0) && ring > 1040 && ring < 1580)
            {
                c = kct_satellite_mix(c, tint, ring < 1140 ? 116 : (ring < 1400 ? 26 : 60));
            }
            sky[y * KCT_SATELLITE_WIDTH + x] = kct_satellite_rgb(c);
        }
    }
    uint32_t seed = 195u + (unsigned)level;
    for(int i = 0; i < 460; ++i)
    {
        seed = 1664525u * seed + 1013904223u;
        const int x = (seed >> 12) % KCT_SATELLITE_WIDTH;
        const int y = (seed >> 2) % KCT_SATELLITE_HEIGHT;
        if((x - 431) * (x - 431) + (y - 207) * (y - 207) < 10200)
            continue;
        if(i % 31 == 0)
        {
            for(int j = -2; j <= 2; ++j)
            {
                kct_satellite_dot(sky, x + j, y, 0x657fe2);
                kct_satellite_dot(sky, x, y + j, 0x657fe2);
            }
        }
        kct_satellite_dot(sky, x, y, i % 5 ? 0x5865a1 : 0xfaffff);
    }
}

static void kct_satellite_sprite(uint16_t *pixels, int x, int y, float dx, float dy, bool ship, int scale,
    uint32_t colour, unsigned tick)
{
    const int extent = 18 * scale;
    for(int row = -extent; row <= extent; ++row)
    {
        for(int col = -extent; col <= extent; ++col)
        {
            const int u = (int)roundf((col * dx + row * dy) / scale);
            const int v = (int)roundf((row * dx - col * dy) / scale);
            const int a = v < 0 ? -v : v;
            const int b = u < 0 ? -u : u;
            uint32_t c = 0;
            if(ship)
            {
                if(tick && u < -6 && u > -16 - (int)(tick % 3) && a < (19 + u) / 2)
                    c = a < 2 ? 0xffef91 : 0xff507f;
                if(u >= -10 && u <= 7 && a <= 10 && a * 2 + u <= 11 && u < a - 1)
                    c = a > 7 ? 0xff4776 : (v < 0 ? 0x83ceff : 0x4269b9);
                if(u >= -8 && u <= 14 && a * 4 <= 17 - u)
                    c = v < 1 ? 0xf1ffff : 0x86b4ef;
                if(u >= -3 && u <= 6 && a <= 2)
                    c = a == 2 ? 0x102657 : (v == -1 ? 0xcaffff : 0x0bbadf);
                if(u >= -10 && u <= -7 && a <= 3)
                    c = u == -10 ? 0xffbd38 : 0x213771;
            }
            else
            {
                if(b <= 14 && a <= 1)
                    c = 0xffbc56;
                if(b >= 6 && b <= 15 && a <= 5)
                {
                    c = a == 5 || b == 6 || b == 15 ? 0xb0deff : ((b % 3 == 0 || a == 0) ? 0x13215b : colour);
                }
                if(b <= 4 && a <= 5)
                    c = a == 5 || b == 4 ? 0xffad45 : 0xffedaf;
                if(b <= 3 && a <= 3)
                    c = 0x252550;
                if(b <= 1 && a <= 1)
                    c = tick % 32 < 16 ? 0xff375d : 0xffffff;
                if(b == 0 && v < -5 && v >= -9)
                    c = 0xf7ffff;
                if(v == -9 && b <= 2)
                    c = 0xff6476;
            }
            if(c)
                kct_satellite_dot(pixels, x + col, y + row, c);
        }
    }
}

void kct_satellite_render(uint16_t *pixels, const uint16_t *sky, const kct_guition_satellite_blaster_game *game)
{
    memcpy(pixels, sky, KCT_SATELLITE_PIXELS * sizeof(*pixels));
    const uint32_t colour = kct_satellite_sectors[game->level].colour;
    if(game->phase == KCT_SATELLITE_TITLE)
    {
        kct_satellite_sprite(pixels, 63, 112, 0.8f, -0.6f, true, 3, colour, 1);
        kct_satellite_sprite(pixels, 411, 62, 0.8f, 0.6f, false, 2, 0x517dfc, 1);
        kct_satellite_sprite(pixels, 54, 203, 0.96f, -0.28f, false, 1, 0xb54cff, 1);
        return;
    }
    // Corner lights mark the wrapping arena inside the two control columns.
    for(int i = 0; i < 4; ++i)
    {
        const int x = i & 1 ? KCT_SATELLITE_X_MAX : KCT_SATELLITE_X_MIN - 1;
        const int y = i & 2 ? KCT_SATELLITE_Y_MAX : 0;
        for(int j = 0; j < 14; ++j)
        {
            kct_satellite_dot(pixels, x + (i & 1 ? -j : j), y, colour);
            kct_satellite_dot(pixels, x, y + (i & 2 ? -j : j), colour);
        }
    }
    for(int d = 22; d <= 34; d += 6)
    {
        const int x = game->ship.x + d * game->dx;
        const int y = game->ship.y + d * game->dy;
        if(x >= KCT_SATELLITE_X_MIN && x < KCT_SATELLITE_X_MAX && y < KCT_SATELLITE_Y_MAX)
            kct_satellite_dot(pixels, x, y, game->firing ? 0xffffff : colour);
    }
    for(int i = 0; i < KCT_SATELLITE_TARGETS; ++i)
    {
        const kct_satellite_body s = game->satellites[i];
        if(!s.life)
            continue;
        const float angle = i * 2.1f + game->tick * 0.009f;
        kct_satellite_sprite(pixels, s.x, s.y, cosf(angle), sinf(angle), false, 1, i % 2 ? 0x557dff : 0xc45eff,
            game->tick);
    }
    for(int i = 0; i < KCT_SATELLITE_BOLTS; ++i)
    {
        const kct_satellite_body b = game->bolts[i];
        if(!b.life)
            continue;
        for(int j = 0; j < 10; ++j)
        {
            const int x = (int)(b.x - b.vx * j / 350);
            const int y = (int)(b.y - b.vy * j / 350);
            kct_satellite_dot(pixels, x, y, j < 4 ? 0xffffff : 0x19edff);
            kct_satellite_dot(pixels, x, y + 1, 0x36ddff);
        }
    }
    for(int i = 0; i < KCT_SATELLITE_BURSTS; ++i)
    {
        const kct_satellite_body b = game->bursts[i];
        if(!b.life)
            continue;
        for(int j = 0; j < 16; ++j)
        {
            const float r = (42 - b.life) * (0.4f + 0.18f * (j % 4));
            const int x = (int)(b.x + r * cosf(j * 2.4f));
            const int y = (int)(b.y + r * sinf(j * 2.4f));
            kct_satellite_dot(pixels, x, y, j % 2 ? 0xff547b : colour);
            kct_satellite_dot(pixels, x + 1, y, 0xffdc63);
            if(b.life > 24)
                kct_satellite_dot(pixels, x, y + 1, 0xffffff);
        }
    }
    if(game->protection)
    {
        for(int j = 0; j < 60; ++j)
        {
            kct_satellite_dot(pixels, game->ship.x + 19 * cosf(j * 0.105f), game->ship.y + 19 * sinf(j * 0.105f),
                game->tick % 16 < 8 ? colour : 0xffffff);
        }
    }
    kct_satellite_sprite(pixels, game->ship.x, game->ship.y, game->dx, game->dy, true, 1, colour,
        (game->controls & KCT_SATELLITE_FORWARD) ? game->tick : 0);
}

// End of file.
