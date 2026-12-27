///
/// @file kct_guition_graphics_benchmark.h
///
/// @brief Shared RGB565 workload and timing rules for both display paths.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#pragma once

#include <stdint.h>
#include <stdbool.h>

enum
{
    KCT_BENCH_WIDTH = 480,
    KCT_BENCH_HEIGHT = 272,
    KCT_BENCH_PIXELS = KCT_BENCH_WIDTH * KCT_BENCH_HEIGHT,
    KCT_BENCH_BLOCKS = 0,
    KCT_BENCH_LINES,
    KCT_BENCH_SHAPES,
    KCT_BENCH_DONE,
    KCT_BENCH_DURATION_US = 240000000,
    KCT_BENCH_STRIPES = KCT_BENCH_HEIGHT / 4,
    KCT_BENCH_TILES = KCT_BENCH_STRIPES * (KCT_BENCH_WIDTH / 4) - 32 * 6,
    KCT_BENCH_BLOCK_FRAMES = (65535 / KCT_BENCH_TILES) + 1,
    KCT_BENCH_LINE_FRAMES = (65535 / KCT_BENCH_STRIPES) + 1
};

typedef struct
{
    unsigned frames[3];
    uint64_t elapsed[3];
} kct_bench_result;

unsigned kct_bench_phase(uint64_t us);

bool kct_bench_record(kct_bench_result *result, uint64_t begin, uint64_t finish);

unsigned kct_bench_rate(unsigned frames, uint64_t us);

unsigned kct_bench_choose(int x, int y);

void kct_bench_menu(uint16_t *pixels, const kct_bench_result *result, unsigned mode);

void kct_bench_render(uint16_t *pixels, unsigned phase, unsigned frame, unsigned fps10);

// End of file.
