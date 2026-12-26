///
/// @file kct_guition_cube_test.c
///
/// @brief Host tests for projection, texture addressing and pixel buffer boundaries.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "kct_guition_cube.h"

static uint16_t guarded[KCT_CUBE_PIXELS + 2];
static uint16_t reference[KCT_CUBE_PIXELS];
static uint16_t test_texture[KCT_CUBE_TEXTURE_PIXELS];
static uint16_t *const pixels = guarded + 1;
static unsigned int rendered;

static void render(const uint16_t *texture, int16_t yaw, int16_t pitch)
{
    guarded[0] = 0xa55au;
    guarded[KCT_CUBE_PIXELS + 1] = 0x5aa5u;
    assert(kct_guition_cube_render(pixels, KCT_CUBE_PIXELS, texture,
        KCT_CUBE_TEXTURE_PIXELS, yaw, pitch));
    assert(guarded[0] == 0xa55au);
    assert(guarded[KCT_CUBE_PIXELS + 1] == 0x5aa5u);
    ++rendered;
}

static void test_rejected_inputs(void)
{
    for(size_t i = 0; i < KCT_CUBE_PIXELS + 2u; ++i) guarded[i] = 0x5a5au;
    assert(!kct_guition_cube_render(NULL, KCT_CUBE_PIXELS, test_texture,
        KCT_CUBE_TEXTURE_PIXELS, 0, 0));
    assert(!kct_guition_cube_render(pixels, KCT_CUBE_PIXELS, NULL,
        KCT_CUBE_TEXTURE_PIXELS, 0, 0));
    assert(!kct_guition_cube_render(pixels, KCT_CUBE_PIXELS - 1u, test_texture,
        KCT_CUBE_TEXTURE_PIXELS, 0, 0));
    assert(!kct_guition_cube_render(pixels, KCT_CUBE_PIXELS, test_texture,
        KCT_CUBE_TEXTURE_PIXELS - 1u, 0, 0));
    for(size_t i = 0; i < KCT_CUBE_PIXELS + 2u; ++i) assert(guarded[i] == 0x5a5au);
}

/// @brief Use an asymmetric U/V encoding to detect mirrored or inverted cardinal faces.
static void test_faces(void)
{
    for(unsigned int v = 0; v < KCT_CUBE_TEXTURE_SIZE; ++v)
        for(unsigned int u = 0; u < KCT_CUBE_TEXTURE_SIZE; ++u)
            test_texture[v * KCT_CUBE_TEXTURE_SIZE + u] = (uint16_t)(0x8000u | u << 7u | v);

    render(test_texture, 0, 0);
    memcpy(reference, pixels, sizeof(reference));
    assert(pixels[0] == KCT_CUBE_BACKGROUND);
    assert(pixels[46u * KCT_CUBE_SIZE + 46u] == KCT_CUBE_EDGE);

    // Check the exact mapping in the interior of the 116x116 front face.
    for(unsigned int y = 47; y < 161; ++y)
    {
        for(unsigned int x = 47; x < 161; ++x)
        {
            const unsigned int u = ((2u * (x - 46u) + 1u) * 127u + 116u) / 232u;
            const unsigned int v = ((2u * (y - 46u) + 1u) * 127u + 116u) / 232u;
            assert(pixels[y * KCT_CUBE_SIZE + x] == test_texture[v * KCT_CUBE_TEXTURE_SIZE + u]);
        }
    }

    const int16_t cardinal[5][2] = {{90, 0}, {-90, 0}, {180, 0}, {0, 90}, {0, -90}};
    for(size_t i = 0; i < sizeof(cardinal) / sizeof(cardinal[0]); ++i)
    {
        render(test_texture, cardinal[i][0], cardinal[i][1]);
        assert(memcmp(reference, pixels, sizeof(reference)) == 0);
    }
    render(test_texture, 30, 24);
    assert(memcmp(reference, pixels, sizeof(reference)) != 0);
    memcpy(reference, pixels, sizeof(reference));
    render(test_texture, 390, -336);
    assert(memcmp(reference, pixels, sizeof(reference)) == 0);
    render(test_texture, 30, -24);
    assert(memcmp(reference, pixels, sizeof(reference)) != 0);
}

/// @brief All non-background pixels in a projected convex cube row should be contiguous.
/// The renderer must also leave the outer canvas margin untouched.
static void check_silhouette(void)
{
    size_t covered = 0;
    for(size_t y = 0; y < KCT_CUBE_SIZE; ++y)
    {
        bool inside = false, ended = false;
        for(size_t x = 0; x < KCT_CUBE_SIZE; ++x)
        {
            const uint16_t pixel = pixels[y * KCT_CUBE_SIZE + x];
            if(pixel == KCT_CUBE_BACKGROUND)
            {
                if(inside) ended = true;
                continue;
            }
            assert(!ended);
            assert(x > 0u && x < KCT_CUBE_SIZE - 1u);
            assert(y > 0u && y < KCT_CUBE_SIZE - 1u);
            assert(pixel == KCT_CUBE_EDGE || (pixel & 0xc000u) == 0x8000u);
            inside = true;
            ++covered;
        }
    }
    assert(covered > 12000u && covered < 25000u);
}

int main(void)
{
    test_rejected_inputs();
    test_faces();
    for(int yaw = -180; yaw <= 180; ++yaw)
    {
        render(test_texture, (int16_t)yaw, (int16_t)((yaw * 7) % 181));
        check_silhouette();
        render(test_texture, (int16_t)((yaw * 11) % 181), (int16_t)yaw);
        check_silhouette();
    }
    for(int yaw = -180; yaw <= 180; yaw += 15)
        for(int pitch = -180; pitch <= 180; pitch += 15)
        {
            render(test_texture, (int16_t)yaw, (int16_t)pitch);
            check_silhouette();
        }

    render(test_texture, INT16_MIN, INT16_MAX);
    check_silhouette();
    render(kct_guition_cube_texture, 30, 24);
    assert(kct_guition_cube_texture[0] == 0u);
    size_t gold = 0;
    for(size_t i = 0; i < KCT_CUBE_PIXELS; ++i)
        if((pixels[i] >> 11u) > 8u && ((pixels[i] >> 5u) & 63u) > 14u &&
            (pixels[i] & 31u) < 7u) ++gold;
    assert(gold > 1000u);
    printf("PASS: %u renders, six cardinal faces, full-angle sweep, bounds and texture.\n", rendered);
    return 0;
}

// End of file.
