///
/// @file kct_guition_graphics_benchmark_test.c
///
/// @brief Verify the complete visible RGB565 sequence, geometry and timing.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "kct_guition_graphics_benchmark.h"

static uint16_t storage[KCT_BENCH_PIXELS + 2];
static uint16_t *const pixels = storage + 1;
static uint16_t reference[KCT_BENCH_PIXELS];

static void check_palette(unsigned phase)
{
    static bool seen[65536];
    memset(seen, 0, sizeof(seen));
    const bool lines = phase == KCT_BENCH_LINES;
    unsigned count = 0;
    const unsigned limit = lines ? KCT_BENCH_LINE_FRAMES : KCT_BENCH_BLOCK_FRAMES;
    for(unsigned frame = 0; frame < limit; ++frame)
    {
        kct_bench_render(pixels, phase, frame, 175);
        for(int y = 0; y < KCT_BENCH_HEIGHT; y += 4)
        {
            const int start = y < 24 ? 128 : 0;
            const int width = lines ? KCT_BENCH_WIDTH - start : 4;
            for(int x = start; x < KCT_BENCH_WIDTH; x += width)
            {
                const uint16_t value = pixels[y * KCT_BENCH_WIDTH + x];
                for(int j = 0; j < 4; ++j)
                    for(int i = 0; i < width; ++i)
                        assert(pixels[(y + j) * KCT_BENCH_WIDTH + x + i] == value);
                if(count < 65536)
                {
                    assert(!seen[value]);
                    seen[value] = true;
                    ++count;
                }
            }
        }
    }
    assert(count == 65536);
    printf("%s: %u colours in %u frames.\n", lines ? "Lines" : "Blocks", count, limit);
}

static void check_clock(void)
{
    kct_bench_result timed = {0};
    uint64_t t = 0;
    while(kct_bench_record(&timed, t, t + 50000u))
        t += 50000u;
    assert(timed.frames[0] == 1200 && timed.frames[1] == 2400 && timed.frames[2] == 1200);
    assert(timed.elapsed[0] + timed.elapsed[1] + timed.elapsed[2] == KCT_BENCH_DURATION_US);
    timed = (kct_bench_result){0};
    t = 0;
    while(kct_bench_record(&timed, t, t + 71231u))
        t += 71231u;
    assert(timed.frames[0] + timed.frames[1] + timed.frames[2] == KCT_BENCH_DURATION_US / 71231u);
    assert(timed.elapsed[0] + timed.elapsed[1] + timed.elapsed[2] == KCT_BENCH_DURATION_US);
}

/// @brief Check complete baseline frames, including the HUD and palette wrap.
static void check_reference_frames(void)
{
    static const uint32_t expected[] = {0x32010165u, 0xcd2af7c5u, 0xe2720ea9u};
    for(unsigned phase = 0; phase < KCT_BENCH_DONE; ++phase)
    {
        uint32_t hash = 2166136261u;
        for(unsigned i = 0; i < 4; ++i)
        {
            kct_bench_render(reference, phase, i * 353u, 185);
            kct_bench_render(pixels, phase, i * 353u, 185);
            assert(memcmp(reference, pixels, sizeof(reference)) == 0);
            for(unsigned j = 0; j < KCT_BENCH_PIXELS; ++j)
                hash = (hash ^ reference[j]) * 16777619u;
        }
        assert(hash == expected[phase]);
    }
}

int main(void)
{
    storage[0] = 0x1234;
    storage[KCT_BENCH_PIXELS + 1] = 0xabcd;
    assert(kct_bench_choose(20, 178) == 1 && kct_bench_choose(459, 237) == 2);
    assert(!kct_bench_choose(240, 202) && !kct_bench_choose(101, 238));
    assert(kct_bench_phase(59999999) == 0 && kct_bench_phase(60000000) == 1);
    assert(kct_bench_phase(179999999) == 1 && kct_bench_phase(180000000) == 2);
    assert(kct_bench_phase(239999999) == 2 && kct_bench_phase(240000000) == 3);
    assert(kct_bench_rate(0, 0) == 0 && kct_bench_rate(4440, 240000000) == 185);
    check_clock();
    check_reference_frames();
    check_palette(KCT_BENCH_BLOCKS);
    check_palette(KCT_BENCH_LINES);
    kct_bench_render(reference, KCT_BENCH_SHAPES, 0, 120);
    kct_bench_render(pixels, KCT_BENCH_SHAPES, 0, 120);
    assert(!memcmp(pixels, reference, sizeof(reference)));
    for(unsigned i = 1; i <= 500; ++i)
    {
        kct_bench_render(pixels, KCT_BENCH_SHAPES, i, 120);
        assert(memcmp(pixels, reference, sizeof(reference)));
    }
    kct_bench_menu(pixels, NULL, 0);
    const kct_bench_result result = {{1200, 2400, 840}, {60000000, 120000000, 60000000}};
    kct_bench_menu(pixels, &result, 1);
    kct_bench_menu(pixels, &result, 2);
    assert(storage[0] == 0x1234 && storage[KCT_BENCH_PIXELS + 1] == 0xabcd);
    puts("PASS: geometry, palettes, controls, timings, shapes and buffer bounds.");
    return 0;
}

// End of file.
