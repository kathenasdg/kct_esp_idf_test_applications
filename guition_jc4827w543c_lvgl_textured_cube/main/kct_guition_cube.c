///
/// @file kct_guition_cube.c
///
/// @brief Allocation-free orthographic texture mapping with integer arithmetic.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include "kct_guition_cube.h"

enum
{
    SCALE = 16384,
    SUBPIXEL = 16,
    HALF_SIDE = 58
};

typedef struct
{
    int32_t x;
    int32_t y;
} kct_cube_point;

/// @brief Quarter-wave Q14 sine table, one entry per degree.
static const int16_t sine_table[91] =
{
    0, 286, 572, 857, 1143, 1428, 1713, 1997, 2280, 2563,
    2845, 3126, 3406, 3686, 3964, 4240, 4516, 4790, 5063, 5334,
    5604, 5872, 6138, 6402, 6664, 6924, 7182, 7438, 7692, 7943,
    8192, 8438, 8682, 8923, 9162, 9397, 9630, 9860, 10087, 10311,
    10531, 10749, 10963, 11174, 11381, 11585, 11786, 11982, 12176, 12365,
    12551, 12733, 12911, 13085, 13255, 13421, 13583, 13741, 13894, 14044,
    14189, 14330, 14466, 14598, 14726, 14849, 14968, 15082, 15191, 15296,
    15396, 15491, 15582, 15668, 15749, 15826, 15897, 15964, 16026, 16083,
    16135, 16182, 16225, 16262, 16294, 16322, 16344, 16362, 16374, 16382,
    16384,
};

static int32_t kct_cube_sine(int32_t degrees)
{
    degrees %= 360;
    if(degrees < 0) degrees += 360;
    if(degrees <= 90) return sine_table[degrees];
    if(degrees <= 180) return sine_table[180 - degrees];
    if(degrees <= 270) return -sine_table[degrees - 180];
    return -sine_table[360 - degrees];
}

static int32_t kct_cube_project_axis(int32_t value)
{
    return value * HALF_SIDE * SUBPIXEL / SCALE;
}

/// @brief Project shared vertices using three basis vectors to keep adjacent faces watertight.
static void kct_cube_project(kct_cube_point vertices[8], int16_t yaw, int16_t pitch)
{
    const int32_t sy = kct_cube_sine(yaw);
    const int32_t cy = kct_cube_sine((int32_t)yaw + 90);
    const int32_t sp = kct_cube_sine(pitch);
    const int32_t cp = kct_cube_sine((int32_t)pitch + 90);
    const kct_cube_point x = {kct_cube_project_axis(cy),
        kct_cube_project_axis(sp * sy / SCALE)};
    const kct_cube_point y = {0, kct_cube_project_axis(cp)};
    const kct_cube_point z = {kct_cube_project_axis(sy),
        kct_cube_project_axis(-sp * cy / SCALE)};
    const int32_t centre = KCT_CUBE_SIZE * SUBPIXEL / 2;

    for(unsigned int i = 0; i < 8u; ++i)
    {
        const int32_t sx = (i & 1u) != 0u ? 1 : -1;
        const int32_t sy_sign = (i & 2u) != 0u ? 1 : -1;
        const int32_t sz = (i & 4u) != 0u ? 1 : -1;
        vertices[i] = (kct_cube_point){centre + sx * x.x + sz * z.x,
            centre + sx * x.y + sy_sign * y.y + sz * z.y};
    }
}

static int32_t kct_cube_min(int32_t a, int32_t b)
{
    return a < b ? a : b;
}

static int32_t kct_cube_max(int32_t a, int32_t b)
{
    return a > b ? a : b;
}

/// @brief Rasterize one affine parallelogram, rejecting edge-on and back-facing faces.
/// @note A convex cube needs neither a depth buffer nor depth sorting after backface culling.
static void kct_cube_draw_face(uint16_t *pixels, const uint16_t *texture,
    kct_cube_point a, kct_cube_point b, kct_cube_point d)
{
    const int32_t ux = b.x - a.x, uy = b.y - a.y;
    const int32_t vx = d.x - a.x, vy = d.y - a.y;
    const int32_t det = ux * vy - uy * vx;
    if(det <= 0) return;

    const kct_cube_point c = {b.x + d.x - a.x, b.y + d.y - a.y};
    const int32_t x0 = kct_cube_max(0, kct_cube_min(kct_cube_min(a.x, b.x),
        kct_cube_min(c.x, d.x)) / SUBPIXEL);
    const int32_t x1 = kct_cube_min(KCT_CUBE_SIZE - 1, kct_cube_max(kct_cube_max(a.x, b.x),
        kct_cube_max(c.x, d.x)) / SUBPIXEL);
    const int32_t y0 = kct_cube_max(0, kct_cube_min(kct_cube_min(a.y, b.y),
        kct_cube_min(c.y, d.y)) / SUBPIXEL);
    const int32_t y1 = kct_cube_min(KCT_CUBE_SIZE - 1, kct_cube_max(kct_cube_max(a.y, b.y),
        kct_cube_max(c.y, d.y)) / SUBPIXEL);

    const int32_t px = x0 * SUBPIXEL + SUBPIXEL / 2 - a.x;
    const int32_t py = y0 * SUBPIXEL + SUBPIXEL / 2 - a.y;
    int32_t row_u = px * vy - py * vx;
    int32_t row_v = ux * py - uy * px;
    const uint32_t area = (uint32_t)det;
    // Draw the outline inside each face. This avoids detached edge pixels and a second
    // edge-rendering pass. The thresholds correspond to about one screen pixel.
    const uint32_t edge_u = (uint32_t)kct_cube_max(kct_cube_max(vx, -vx),
        kct_cube_max(vy, -vy)) * SUBPIXEL;
    const uint32_t edge_v = (uint32_t)kct_cube_max(kct_cube_max(ux, -ux),
        kct_cube_max(uy, -uy)) * SUBPIXEL;

    // Increment the two barycentric numerators rather than recomputing cross products.
    for(int32_t y = y0; y <= y1; ++y)
    {
        int32_t nu = row_u;
        int32_t nv = row_v;
        uint16_t *row = pixels + (size_t)y * KCT_CUBE_SIZE;
        for(int32_t x = x0; x <= x1; ++x)
        {
            if((uint32_t)nu <= area && (uint32_t)nv <= area)
            {
                const uint32_t un = (uint32_t)nu, vn = (uint32_t)nv;
                if(un <= edge_u || area - un <= edge_u || vn <= edge_v || area - vn <= edge_v)
                {
                    row[x] = KCT_CUBE_EDGE;
                }
                else
                {
                    const uint32_t u = (un * (KCT_CUBE_TEXTURE_SIZE - 1u) + area / 2u) / area;
                    const uint32_t v = (vn * (KCT_CUBE_TEXTURE_SIZE - 1u) + area / 2u) / area;
                    row[x] = texture[v * KCT_CUBE_TEXTURE_SIZE + u];
                }
            }
            nu += SUBPIXEL * vy;
            nv -= SUBPIXEL * uy;
        }
        row_u -= SUBPIXEL * vx;
        row_v += SUBPIXEL * ux;
    }
}

bool kct_guition_cube_render(uint16_t *pixels, size_t pixel_count,
    const uint16_t *texture, size_t texture_count, int16_t yaw, int16_t pitch)
{
    if(pixels == NULL || texture == NULL || pixel_count < KCT_CUBE_PIXELS ||
        texture_count < KCT_CUBE_TEXTURE_PIXELS)
    {
        return false;
    }

    // The face corners are ordered upper left, upper right, lower right, lower left
    // when viewed from outside the unrotated face. Positive projected area is visible.
    static const uint8_t faces[6][4] =
    {
        {4, 5, 7, 6}, {1, 0, 2, 3}, {5, 1, 3, 7},
        {0, 4, 6, 2}, {0, 1, 5, 4}, {6, 7, 3, 2}
    };
    kct_cube_point vertices[8];
    kct_cube_project(vertices, yaw, pitch);

    for(size_t i = 0; i < KCT_CUBE_PIXELS; ++i) pixels[i] = KCT_CUBE_BACKGROUND;
    for(size_t i = 0; i < 6u; ++i)
    {
        kct_cube_draw_face(pixels, texture, vertices[faces[i][0]],
            vertices[faces[i][1]], vertices[faces[i][3]]);
    }
    return true;
}

// End of file.
