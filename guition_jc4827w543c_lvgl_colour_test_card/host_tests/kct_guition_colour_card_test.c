///
/// @file kct_guition_colour_card_test.c
///
/// @brief Native RGB565 test card and framework version integration tests.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "kct_framework_version.h"
#include "kct_guition_colour_card.h"

static uint16_t storage[KCT_COLOUR_CARD_PIXELS + 2u];
static uint16_t *const pixels = &storage[1];

static uint16_t pixel(unsigned int x, unsigned int y)
{
    assert(x < KCT_COLOUR_CARD_WIDTH && y < KCT_COLOUR_CARD_HEIGHT);
    return pixels[(size_t)y * KCT_COLOUR_CARD_WIDTH + x];
}

/// @brief Verify all bar pixels, exact 565 channel order and full screen border.
static void kct_guition_colour_card_test_bars(void)
{
    static const uint16_t expected[] =
    {
        0xffffu, 0xffe0u, 0x07ffu, 0x07e0u, 0xf81fu, 0xf800u, 0x001fu, 0u
    };

    for(unsigned int x = 0u; x < KCT_COLOUR_CARD_WIDTH; x++)
    {
        assert(pixel(x, 0u) == 0xffffu);
        assert(pixel(x, KCT_COLOUR_CARD_HEIGHT - 1u) == 0xffffu);
    }

    for(unsigned int y = 0u; y < KCT_COLOUR_CARD_HEIGHT; y++)
    {
        assert(pixel(0u, y) == 0xffffu);
        assert(pixel(KCT_COLOUR_CARD_WIDTH - 1u, y) == 0xffffu);
    }

    for(unsigned int bar = 0u; bar < KCT_COLOUR_CARD_BAR_COUNT; bar++)
    {
        for(unsigned int y = KCT_COLOUR_CARD_BAR_Y;
            y < KCT_COLOUR_CARD_BAR_Y + KCT_COLOUR_CARD_BAR_HEIGHT; y++)
        {
            for(unsigned int x = KCT_COLOUR_CARD_LEFT + bar * KCT_COLOUR_CARD_BAR_WIDTH;
                x < KCT_COLOUR_CARD_LEFT + (bar + 1u) * KCT_COLOUR_CARD_BAR_WIDTH; x++)
            {
                assert(pixel(x, y) == expected[bar]);
            }
        }
    }
}

/// @brief Verify all sixteen grey steps and every quantized channel-ramp code.
static void kct_guition_colour_card_test_ramps(void)
{
    const unsigned int step_width = KCT_COLOUR_CARD_CONTENT_WIDTH / KCT_COLOUR_CARD_GREY_STEPS;
    for(unsigned int step = 0u; step < KCT_COLOUR_CARD_GREY_STEPS; step++)
    {
        const uint16_t value = pixel(KCT_COLOUR_CARD_LEFT + step * step_width, KCT_COLOUR_CARD_GREY_Y);
        const unsigned int level = step * 17u;
        assert((value >> 11u) == level / 8u);
        assert(((value >> 5u) & 63u) == level / 4u);
        assert((value & 31u) == level / 8u);

        for(unsigned int x = 0u; x < step_width; x++)
        {
            assert(pixel(KCT_COLOUR_CARD_LEFT + step * step_width + x, KCT_COLOUR_CARD_GREY_Y) == value);
        }
    }

    bool red_codes[32] = {false};
    bool green_codes[64] = {false};
    bool blue_codes[32] = {false};
    for(unsigned int i = 0u; i < KCT_COLOUR_CARD_RAMP_WIDTH; i++)
    {
        const unsigned int x = KCT_COLOUR_CARD_RAMP_X + i;
        const unsigned int level = i * 255u / (KCT_COLOUR_CARD_RAMP_WIDTH - 1u);
        const uint16_t red = pixel(x, KCT_COLOUR_CARD_RAMP_Y);
        const uint16_t green = pixel(x, KCT_COLOUR_CARD_RAMP_Y + KCT_COLOUR_CARD_RAMP_HEIGHT);
        const uint16_t blue = pixel(x, KCT_COLOUR_CARD_RAMP_Y + 2u * KCT_COLOUR_CARD_RAMP_HEIGHT);
        const uint16_t grey = pixel(x, KCT_COLOUR_CARD_RAMP_Y + 3u * KCT_COLOUR_CARD_RAMP_HEIGHT);
        assert(red == (level / 8u) * 2048u);
        assert(green == (level / 4u) * 32u);
        assert(blue == level / 8u);
        assert(grey == (red | green | blue));
        red_codes[red >> 11u] = true;
        green_codes[green >> 5u] = true;
        blue_codes[blue] = true;
    }
    for(unsigned int value = 0u; value < 32u; value++)
    {
        assert(red_codes[value] && blue_codes[value]);
    }
    for(unsigned int value = 0u; value < 64u; value++)
    {
        assert(green_codes[value]);
    }
}

/// @brief Check pixel alternation, geometry and shadow/highlight patches.
static void kct_guition_colour_card_test_details(void)
{
    for(unsigned int y = 0u; y < KCT_COLOUR_CARD_DETAIL_HEIGHT; y++)
    {
        for(unsigned int x = 0u; x < KCT_COLOUR_CARD_DETAIL_WIDTH; x++)
        {
            assert(pixel(KCT_COLOUR_CARD_LEFT + x, KCT_COLOUR_CARD_DETAIL_Y + y) ==
                (((x + y) % 2u) != 0u ? 0xffffu : 0u));
            assert(pixel(KCT_COLOUR_CARD_LEFT + KCT_COLOUR_CARD_DETAIL_PITCH + x,
                KCT_COLOUR_CARD_DETAIL_Y + y) ==
                (((y < KCT_COLOUR_CARD_DETAIL_HEIGHT / 2u ? x : y) % 2u) != 0u ? 0xffffu : 0u));
        }
    }

    const unsigned int cx = KCT_COLOUR_CARD_LEFT + 2u * KCT_COLOUR_CARD_DETAIL_PITCH +
        KCT_COLOUR_CARD_DETAIL_WIDTH / 2u;
    const unsigned int cy = KCT_COLOUR_CARD_DETAIL_Y + KCT_COLOUR_CARD_DETAIL_HEIGHT / 2u;
    assert(pixel(cx, cy) == 0xffffu);
    assert(pixel(cx + 9u, cy + 9u) == 0xffffu);
    assert(pixel(cx + 18u, cy + 18u) != 0xffffu);
    assert(pixel(cx + 19u, cy + 18u) == 0xffffu);
    assert(pixel(cx + 5u, cy + 5u) == 0u);

    const unsigned int start = KCT_COLOUR_CARD_LEFT + 3u * KCT_COLOUR_CARD_DETAIL_PITCH;
    const unsigned int step_width = KCT_COLOUR_CARD_DETAIL_WIDTH / 5u;
    for(unsigned int step = 0u; step < 5u; step++)
    {
        const unsigned int x = start + step * step_width;
        const uint16_t dark = pixel(x, KCT_COLOUR_CARD_DETAIL_Y);
        const uint16_t light = pixel(x, cy);
        assert((dark >> 11u) == step);
        assert((light >> 11u) == (223u + step * 8u) / 8u);
        if(step != 0u)
        {
            assert(dark > pixel(x - 1u, KCT_COLOUR_CARD_DETAIL_Y));
            assert(light > pixel(x - 1u, cy));
        }
    }
}

/// @brief Confirm the live header formats the full version used by the LVGL label.
static void kct_guition_colour_card_test_version(void)
{
    const kct_framework_version version = kct_framework_version_get();
    // The core version test checks the exact framework name. Avoid a second hard-coded
    // branding string here; verify the formatted version suffix and the label's buffer.
    char expected_number[80];
    const int number_length = snprintf(expected_number, sizeof(expected_number), "%u.%u.%u.%u.%u",
        version.year, version.month, version.day, version.development_version,
        (unsigned int)version.supported_version);
    assert(number_length > 0 && (size_t)number_length < sizeof(expected_number));

    char displayed[80];
    const int name_length = kct_framework_version_format_name(displayed, sizeof(displayed));
    assert(name_length > number_length + 2 && (size_t)name_length < sizeof(displayed));
    assert(name_length == kct_framework_version_format_name(NULL, 0u));
    const size_t number_offset = (size_t)(name_length - number_length);
    assert(displayed[number_offset - 2u] == ':' && displayed[number_offset - 1u] == ' ');
    assert(strcmp(displayed + number_offset, expected_number) == 0);
    puts(displayed);
}

int main(void)
{
    storage[0] = 0x1234u;
    storage[KCT_COLOUR_CARD_PIXELS + 1u] = 0x5678u;
    pixels[0] = 0xabcdu;

    assert(!kct_guition_colour_card_render(NULL, KCT_COLOUR_CARD_PIXELS));
    assert(!kct_guition_colour_card_render(pixels, KCT_COLOUR_CARD_PIXELS - 1u));
    assert(pixels[0] == 0xabcdu);

    assert(kct_guition_colour_card_render(pixels, KCT_COLOUR_CARD_PIXELS));
    assert(storage[0] == 0x1234u && storage[KCT_COLOUR_CARD_PIXELS + 1u] == 0x5678u);

    kct_guition_colour_card_test_bars();
    kct_guition_colour_card_test_ramps();
    kct_guition_colour_card_test_details();
    kct_guition_colour_card_test_version();

    puts("RGB565 colour bars, ramps, geometry, memory bounds and version integration: PASS.");
    return 0;
}

// End of file.
