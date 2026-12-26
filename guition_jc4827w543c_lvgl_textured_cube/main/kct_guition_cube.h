///
/// @file kct_guition_cube.h
///
/// @brief Fixed-point textured cube renderer, independent of ESP-IDF and LVGL.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum
{
    KCT_CUBE_SIZE = 208,
    KCT_CUBE_PIXELS = KCT_CUBE_SIZE * KCT_CUBE_SIZE,
    KCT_CUBE_TEXTURE_SIZE = 128,
    KCT_CUBE_TEXTURE_PIXELS = KCT_CUBE_TEXTURE_SIZE * KCT_CUBE_TEXTURE_SIZE,
    KCT_CUBE_BACKGROUND = 0x1083,
    KCT_CUBE_EDGE = 0x6b48
};

extern const uint16_t kct_guition_cube_texture[KCT_CUBE_TEXTURE_PIXELS];

/// @brief Project and texture the visible cube faces into a caller-owned RGB565 buffer.
/// @note Pixel and texture counts are in uint16_t elements, not bytes. Buffers must not overlap.
/// @return False for a null or undersized buffer; no pixels are written in that case.
bool kct_guition_cube_render(uint16_t *pixels, size_t pixel_count,
    const uint16_t *texture, size_t texture_count, int16_t yaw, int16_t pitch);

// End of file.
