///
/// @file kct_guition_prism_art.c
///
/// @brief Original jewel-like block art, landing outlines and animated row sweeps.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include "kct_guition_prism_art.h"

typedef struct
{
    uint16_t *pixels;
    int width;
    int height;
} kct_guition_prism_surface;

// Coral, jade, violet, amber, azure, rose, teal and periwinkle.
static const uint32_t palette[KCT_PRISM_SHAPES] =
{
    0xff8270u, 0x6cf0aau, 0xae8affu, 0xffcb69u,
    0x68bfffu, 0xf47ebfu, 0x4de3e3u, 0x8d9bffu
};

static uint16_t kct_guition_prism_rgb565(uint32_t colour)
{
    return (uint16_t)(((colour >> 8u) & 0xf800u) |
        ((colour >> 5u) & 0x07e0u) | ((colour >> 3u) & 0x001fu));
}

uint32_t kct_guition_prism_mix(uint32_t a, uint32_t b, unsigned int alpha)
{
    if(alpha > 255u)
    {
        alpha = 255u;
    }
    const unsigned int inverse = 255u - alpha;
    const unsigned int red = (((a >> 16u) & 255u) * inverse + ((b >> 16u) & 255u) * alpha) / 255u;
    const unsigned int green = (((a >> 8u) & 255u) * inverse + ((b >> 8u) & 255u) * alpha) / 255u;
    const unsigned int blue = ((a & 255u) * inverse + (b & 255u) * alpha) / 255u;

    return (red << 16u) | (green << 8u) | blue;
}

/// @brief Three-stop colour interpolation, with a shared midpoint.
static uint32_t kct_guition_prism_spectrum(uint32_t left, uint32_t centre, uint32_t right,
    unsigned int position, unsigned int extent)
{
    const unsigned int half = extent / 2u;
    if(position <= half)
    {
        return kct_guition_prism_mix(left, centre, position * 255u / half);
    }
    return kct_guition_prism_mix(centre, right, (position - half) * 255u / (extent - half));
}

bool kct_guition_prism_draw_background(uint16_t *pixels, size_t capacity)
{
    if(pixels == NULL || capacity < KCT_PRISM_BACKGROUND_PIXELS)
    {
        return false;
    }

    // Static sapphire, orchid and emerald lighting with subtle diagonal facets.
    // Generated once during startup, independently of the animated board.
    for(unsigned int y = 0u; y < KCT_PRISM_BACKGROUND_HEIGHT; ++y)
    {
        const unsigned int shade = y * 255u / (KCT_PRISM_BACKGROUND_HEIGHT - 1u);
        const uint32_t left = kct_guition_prism_mix(0x934573u, 0x391d55u, shade);
        const uint32_t centre = kct_guition_prism_mix(0x4359a5u, 0x33245du, shade);
        const uint32_t right = kct_guition_prism_mix(0x268c83u, 0x173d68u, shade);
        for(unsigned int x = 0u; x < KCT_PRISM_BACKGROUND_WIDTH; ++x)
        {
            uint32_t colour = kct_guition_prism_spectrum(left, centre, right, x,
                KCT_PRISM_BACKGROUND_WIDTH - 1u);
            const unsigned int facet = (x + 2u * y) % 112u;
            if(facet < 35u)
            {
                colour = kct_guition_prism_mix(colour, 0xc98bdfu, 25u);
            }
            else if(facet > 105u)
            {
                colour = kct_guition_prism_mix(colour, 0x9ed8e8u, 38u);
            }
            pixels[(size_t)y * KCT_PRISM_BACKGROUND_WIDTH + x] = kct_guition_prism_rgb565(colour);
        }
    }

    return true;
}

static void kct_guition_prism_pixel(kct_guition_prism_surface surface, int x, int y, uint32_t colour)
{
    if(x >= 0 && y >= 0 && x < surface.width && y < surface.height)
    {
        surface.pixels[(size_t)y * (size_t)surface.width + (size_t)x] =
            kct_guition_prism_rgb565(colour);
    }
}

static void kct_guition_prism_rectangle(kct_guition_prism_surface surface, int x, int y,
    int width, int height, uint32_t colour)
{
    for(int row = y; row < y + height; ++row)
    {
        for(int column = x; column < x + width; ++column)
        {
            kct_guition_prism_pixel(surface, column, row, colour);
        }
    }
}

/// @brief Hand-shaded jewel face with highlight, beveled edge and depth.
static void kct_guition_prism_jewel(kct_guition_prism_surface surface, int x, int y, int size,
    uint32_t colour, bool ghost, bool active)
{
    const uint32_t dark = kct_guition_prism_mix(colour, 0x10152au, 133u);
    const uint32_t light = kct_guition_prism_mix(colour, 0xffffffu, 155u);
    const uint32_t outline = kct_guition_prism_mix(colour, 0x22344cu, 84u);
    for(int row = 1; row < size - 1; ++row)
    {
        for(int column = 1; column < size - 1; ++column)
        {
            const bool clipped_corner = (column == 1 || column == size - 2) &&
                (row == 1 || row == size - 2);
            if(clipped_corner)
            {
                continue;
            }
            const bool edge = column == 1 || row == 1 || column == size - 2 || row == size - 2;
            if(ghost)
            {
                if(edge && ((row + column) % 3 != 0))
                {
                    kct_guition_prism_pixel(surface, x + column, y + row, outline);
                }
                continue;
            }

            uint32_t pixel;
            if(row == 1 || column == 1)
            {
                pixel = light;
            }
            else if(row == size - 2 || column == size - 2)
            {
                pixel = dark;
            }
            else
            {
                // Faceted diagonal gleam, with a darker foot to show depth.
                const unsigned int shade = (unsigned int)(row * 110 / size);
                pixel = kct_guition_prism_mix(colour, dark, shade);
                if(column + row < size - 1)
                {
                    pixel = kct_guition_prism_mix(pixel, light, 60u);
                }
                if(active)
                {
                    pixel = kct_guition_prism_mix(pixel, 0xffffffu, 18u);
                }
            }
            kct_guition_prism_pixel(surface, x + column, y + row, pixel);
        }
    }
    if(!ghost)
    {
        kct_guition_prism_pixel(surface, x + 2, y + 2, 0xf0ffffu);
        kct_guition_prism_pixel(surface, x + 3, y + 2, light);
    }
}

static void kct_guition_prism_piece_art(kct_guition_prism_surface surface,
    unsigned int kind, unsigned int rotation, int x, int y, int size, bool ghost, bool active)
{
    const kct_guition_prism_shape shape = kct_guition_prism_shape_at(kind, rotation);
    if(kind >= KCT_PRISM_SHAPES)
    {
        return;
    }
    for(unsigned int row = 0u; row < shape.height; ++row)
    {
        for(unsigned int column = 0u; column < shape.width; ++column)
        {
            if((shape.mask & (1u << (row * 4u + column))) != 0u)
            {
                kct_guition_prism_jewel(surface, x + (int)column * size, y + (int)row * size,
                    size, palette[kind], ghost, active);
            }
        }
    }
}

bool kct_guition_prism_draw_board(uint16_t *pixels, size_t capacity, const kct_guition_prism_game *game)
{
    if(pixels == NULL || game == NULL || capacity < KCT_PRISM_ART_PIXELS)
    {
        return false;
    }

    const kct_guition_prism_surface surface = {pixels, KCT_PRISM_ART_WIDTH, KCT_PRISM_ART_HEIGHT};
    // The frame moves from orchid through sapphire to teal. Inside the well,
    // muted violet, blue and green columns keep the saturated jewels legible.
    for(int y = 0; y < surface.height; ++y)
    {
        const unsigned int shade = (unsigned int)(y * 255 / (surface.height - 1));
        const uint32_t left = kct_guition_prism_mix(0xb35c9bu, 0x53367bu, shade);
        const uint32_t right = kct_guition_prism_mix(0x5694d2u, 0x238b79u, shade);
        const uint32_t upper_left = kct_guition_prism_mix(0x352149u, 0x201634u, shade);
        const uint32_t upper_middle = kct_guition_prism_mix(0x203e63u, 0x152340u, shade);
        const uint32_t upper_right = kct_guition_prism_mix(0x23534bu, 0x12332fu, shade);
        uint32_t well[KCT_PRISM_COLUMNS], grid[KCT_PRISM_COLUMNS], glint[KCT_PRISM_COLUMNS];
        for(unsigned int column = 0u; column < KCT_PRISM_COLUMNS; ++column)
        {
            well[column] = kct_guition_prism_spectrum(upper_left, upper_middle, upper_right,
                column, KCT_PRISM_COLUMNS - 1u);
            grid[column] = kct_guition_prism_mix(well[column], 0xa4baddu, 42u);
            glint[column] = kct_guition_prism_mix(well[column], 0xcebdffu, 23u);
        }
        for(int x = 0; x < surface.width; ++x)
        {
            const int bx = x - KCT_PRISM_FIELD_X;
            const int by = y - KCT_PRISM_FIELD_Y;
            uint32_t colour;
            if(bx >= 0 && by >= 0 && bx < KCT_PRISM_BOARD_WIDTH && by < KCT_PRISM_BOARD_HEIGHT)
            {
                const unsigned int column = (unsigned int)bx / KCT_PRISM_CELL;
                colour = well[column];
                if(bx % KCT_PRISM_CELL == 0 || by % KCT_PRISM_CELL == 0)
                {
                    colour = grid[column];
                }
                else if(bx % KCT_PRISM_CELL == 2 && by % KCT_PRISM_CELL == 2)
                {
                    colour = glint[column];
                }
            }
            else
            {
                colour = kct_guition_prism_mix(left, right, (unsigned int)(x * 255 / (surface.width - 1)));
                if(x == 0 || y == 0)
                {
                    colour = kct_guition_prism_mix(colour, 0xffe8f3u, 100u);
                }
                else if(x == surface.width - 1 || y == surface.height - 1)
                {
                    colour = kct_guition_prism_mix(colour, 0x121a32u, 115u);
                }
            }
            surface.pixels[(size_t)y * (size_t)surface.width + (size_t)x] =
                kct_guition_prism_rgb565(colour);
        }
    }

    // Contrasting luminous rails on either side of the well.
    kct_guition_prism_rectangle(surface, 3, 10, 2, 45, 0xffb87du);
    kct_guition_prism_rectangle(surface, surface.width - 5, surface.height - 55, 2, 45, 0x7af6d5u);

    for(int y = 0; y < KCT_PRISM_ROWS; ++y)
    {
        for(int x = 0; x < KCT_PRISM_COLUMNS; ++x)
        {
            const uint8_t kind = game->cells[y][x];
            if(kind != 0u && kind <= KCT_PRISM_SHAPES)
            {
                kct_guition_prism_jewel(surface, KCT_PRISM_FIELD_X + x * KCT_PRISM_CELL,
                    KCT_PRISM_FIELD_Y + y * KCT_PRISM_CELL, KCT_PRISM_CELL, palette[kind - 1u],
                    false, false);
            }
        }
    }
    if(game->clear_mask != 0u)
    {
        // A bright sweep crosses from the centre to both edges of each row.
        unsigned int progress = game->clear_microseconds / 1000u;
        if(progress > KCT_PRISM_CLEAR_MS)
        {
            progress = KCT_PRISM_CLEAR_MS;
        }
        const int extent = 6 + (int)(progress * (KCT_PRISM_BOARD_WIDTH / 2u) / KCT_PRISM_CLEAR_MS);
        const int centre = KCT_PRISM_FIELD_X + KCT_PRISM_BOARD_WIDTH / 2;
        for(unsigned int y = 0u; y < KCT_PRISM_ROWS; ++y)
        {
            if((game->clear_mask & (1u << y)) != 0u)
            {
                const int top = KCT_PRISM_FIELD_Y + (int)y * KCT_PRISM_CELL;
                for(int x = KCT_PRISM_FIELD_X; x < KCT_PRISM_FIELD_X + KCT_PRISM_BOARD_WIDTH; ++x)
                {
                    int distance = x - centre;
                    if(distance < 0)
                    {
                        distance = -distance;
                    }
                    if(distance <= extent)
                    {
                        const uint32_t glow = distance >= extent - 5 ? 0xffffffu : 0x75e9ebu;
                        kct_guition_prism_rectangle(surface, x, top + 3, 1, 6, glow);
                        kct_guition_prism_pixel(surface, x, top + 2, 0xafffffu);
                    }
                }
            }
        }
    }
    else if(game->phase != KCT_PRISM_OVER && kct_guition_prism_fits(game, game->piece))
    {
        const int x = KCT_PRISM_FIELD_X + game->piece.x * KCT_PRISM_CELL;
        const int y = KCT_PRISM_FIELD_Y + game->piece.y * KCT_PRISM_CELL;
        const int landing = kct_guition_prism_landing(game);
        if(landing > game->piece.y)
        {
            kct_guition_prism_piece_art(surface, game->piece.kind, game->piece.rotation,
                x, KCT_PRISM_FIELD_Y + landing * KCT_PRISM_CELL, KCT_PRISM_CELL, true, false);
        }
        kct_guition_prism_piece_art(surface, game->piece.kind, game->piece.rotation,
            x, y, KCT_PRISM_CELL, false, true);
    }

    return true;
}

bool kct_guition_prism_draw_preview(uint16_t *pixels, size_t capacity, const kct_guition_prism_game *game)
{
    if(pixels == NULL || game == NULL || capacity < KCT_PRISM_PREVIEW_PIXELS)
    {
        return false;
    }
    const kct_guition_prism_surface surface = {pixels, KCT_PRISM_PREVIEW_WIDTH, KCT_PRISM_PREVIEW_HEIGHT};
    for(int y = 0; y < surface.height; ++y)
    {
        for(int x = 0; x < surface.width; ++x)
        {
            const bool first = x < surface.width / 2;
            const unsigned int shade = (unsigned int)(y * 255 / (surface.height - 1));
            uint32_t colour = first ? kct_guition_prism_mix(0x49326bu, 0x242344u, shade) :
                kct_guition_prism_mix(0x205e57u, 0x133a45u, shade);
            if(y == 0 || y == surface.height - 1 || x == 0 || x == 63 || x == 127)
            {
                colour = first ? 0x9c78c5u : 0x57a99eu;
            }
            kct_guition_prism_pixel(surface, x, y, colour);
        }
    }

    for(unsigned int index = 0u; index < KCT_PRISM_NEXT; ++index)
    {
        const unsigned int kind = game->next[index];
        const kct_guition_prism_shape shape = kct_guition_prism_shape_at(kind, 0u);
        const int size = index == 0u ? 14 : 12;
        const int x = (int)index * 64 + (64 - (int)shape.width * size) / 2;
        const int y = (KCT_PRISM_PREVIEW_HEIGHT - (int)shape.height * size) / 2;
        kct_guition_prism_piece_art(surface, kind, 0u, x, y, size, false, index == 0u);
    }
    return true;
}

// End of file.
