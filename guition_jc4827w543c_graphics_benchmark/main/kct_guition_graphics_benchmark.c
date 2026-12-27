///
/// @file kct_guition_graphics_benchmark.c
///
/// @brief Deterministic patterns, native touch menu and live FPS overlay.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <stdio.h>
#include <string.h>

#include "kct_guition_graphics_benchmark.h"

enum
{
    W = KCT_BENCH_WIDTH,
    H = KCT_BENCH_HEIGHT,
    ink = 0x0864,
    mint = 0x57fa,
    gold = 0xfe68
};

unsigned kct_bench_phase(uint64_t us)
{
    if(us < 60000000u)
        return KCT_BENCH_BLOCKS;
    if(us < 180000000u)
        return KCT_BENCH_LINES;
    if(us < KCT_BENCH_DURATION_US)
        return KCT_BENCH_SHAPES;
    return KCT_BENCH_DONE;
}

/// @brief Charge each frame to its starting phase. Exclude late completions.
bool kct_bench_record(kct_bench_result *result, uint64_t begin, uint64_t finish)
{
    const unsigned phase = kct_bench_phase(begin);
    if(phase == KCT_BENCH_DONE || finish < begin)
        return false;
    const bool completed = finish <= KCT_BENCH_DURATION_US;
    result->elapsed[phase] += (completed ? finish : KCT_BENCH_DURATION_US) - begin;
    if(completed)
        ++result->frames[phase];
    return finish < KCT_BENCH_DURATION_US;
}

unsigned kct_bench_rate(unsigned frames, uint64_t us)
{
    return us ? (unsigned)(((uint64_t)frames * 10000000u + us / 2) / us) : 0;
}

// Xor shifts and odd multipliers are bijections on 16 bits. The next cycle
// starts with a different key. No palette allocation or repeated random picks.
static inline uint16_t shuffle(uint16_t x)
{
    x ^= x >> 7;
    x = (uint16_t)(x * 51341u);
    x ^= x >> 5;
    x = (uint16_t)(x * 31765u);
    return x ^ (x >> 8);
}

static inline uint16_t colour_key(uint32_t index)
{
    return (uint16_t)(index + (index >> 16) * 40503u + 19217u);
}

static inline void span(uint16_t *p, int length, uint16_t value)
{
    if(length <= 0)
        return;
    if((uintptr_t)p & 2u)
    {
        *p++ = value;
        --length;
    }
    // The odd leading pixel has been peeled. Allow aligned word stores on Xtensa.
    p = __builtin_assume_aligned(p, 4);
    const uint32_t pair = value * 65537u;
    while(length >= 16)
    {
        for(int i = 0; i < 16; i += 2)
            memcpy(p + i, &pair, sizeof(pair));
        p += 16;
        length -= 16;
    }
    while(length >= 2)
    {
        memcpy(p, &pair, sizeof(pair));
        p += 2;
        length -= 2;
    }
    if(length)
        *p = value;
}

static void box(uint16_t *p, int x, int y, int width, int height, uint16_t value)
{
    for(int i = y; i < y + height; ++i)
        span(p + i * W + x, width, value);
}

static void patterns(uint16_t *p, bool lines, unsigned frame)
{
    if(lines)
    {
        uint32_t next = frame * KCT_BENCH_STRIPES;
        for(int y = 0; y < H; y += 4, p += W * 4)
            span(p, W * 4, shuffle(colour_key(next++)));
        return;
    }

    // Expand a row in internal stack memory. Never read back a freshly written PSRAM row.
    uint32_t row[W / 2];
    uint32_t next = frame * KCT_BENCH_TILES;
    for(int y = 0; y < H; y += 4, p += W * 4)
    {
        const int start = y < 24 ? 128 : 0;
        // Hoist the palette key out of the inner loop, splitting at a cycle wrap.
        unsigned x = start / 2;
        while(x < W / 2)
        {
            const unsigned left = 65536u - (uint16_t)next;
            const unsigned count = (W / 2 - x) / 2;
            const unsigned run = count < left ? count : left;
            uint16_t key = colour_key(next);
            next += run;
            for(unsigned end = x + 2 * run; x < end; x += 2)
            {
                const uint32_t pair = shuffle(key++) * 65537u;
                row[x] = row[x + 1] = pair;
            }
        }
        for(int i = 0; i < 4; ++i)
            memcpy(p + i * W + start, row + start / 2, (W - start) * sizeof(*p));
    }
}

static unsigned pick(uint32_t *seed, unsigned limit)
{
    *seed = *seed * 1664525u + 1013904223u;
    return (*seed >> 16) * limit >> 16;
}

static void shapes(uint16_t *p, unsigned frame)
{
    uint32_t seed = 0xc127e193u ^ (frame * 0x9e3779b9u);
    span(p, W * H, ink);
    for(int i = 0; i < 48; ++i)
    {
        const unsigned type = pick(&seed, 4);
        const int r = 6 + (int)pick(&seed, 34);
        const int cx = r + (int)pick(&seed, W - 2 * r);
        const int cy = r + (int)pick(&seed, H - 2 * r);
        const uint16_t c = (uint16_t)pick(&seed, 65536u);
        int circle = 0;
        for(int y = -r; y <= r; ++y)
        {
            int dx = r;
            if(type == 0)
            {
                // Follow the disk edge with integer scanlines, without sqrt.
                const int square = r * r - y * y;
                while((circle + 1) * (circle + 1) <= square)
                    ++circle;
                while(circle * circle > square)
                    --circle;
                dx = circle;
            }
            else if(type == 1)
                dx = (y + r) / 2;
            else if(type == 2)
                dx = r - (y < 0 ? -y : y);
            span(p + (cy + y) * W + cx - dx, 2 * dx + 1, c);
        }
    }
}

// Five-column capitals and numerals for both paths, including the native menu.
static const uint8_t glyphs[][5] =
{
    {62,65,65,65,62},{0,66,127,64,0},{98,81,73,73,70},{34,65,73,73,54},
    {24,20,18,127,16},{39,69,69,69,57},{62,73,73,73,48},{1,113,9,5,3},
    {54,73,73,73,54},{6,73,73,73,62},
    {126,9,9,9,126},{127,73,73,73,54},{62,65,65,65,34},{127,65,65,34,28},
    {127,73,73,73,65},{127,9,9,9,1},{62,65,73,73,122},{127,8,8,8,127},
    {0,65,127,65,0},{32,64,65,63,1},{127,8,20,34,65},{127,64,64,64,64},
    {127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},{127,9,9,9,6},
    {62,65,81,33,94},{127,9,25,41,70},{38,73,73,73,50},{1,1,127,1,1},
    {63,64,64,64,63},{31,32,64,32,31},{127,32,24,32,127},{99,20,8,20,99},
    {3,4,120,4,3},{97,81,73,69,67},{0,96,96,0,0},{8,8,8,8,8}
};

static void text(uint16_t *p, int x, int y, const char *s, int scale, uint16_t c)
{
    for(; *s && x + 5 * scale <= W; ++s, x += 6 * scale)
    {
        if(*s == ' ')
            continue;
        const int index = *s >= 'A' && *s <= 'Z' ? *s - 'A' + 10 :
            *s >= '0' && *s <= '9'               ? *s - '0' :
            *s == '.'                            ? 36 :
                                                   37;
        for(int i = 0; i < 5; ++i)
        {
            for(int j = 0; j < 7; ++j)
            {
                if(glyphs[index][i] & (1u << j))
                    box(p, x + i * scale, y + j * scale, scale, scale, c);
            }
        }
    }
}

void kct_bench_render(uint16_t *p, unsigned phase, unsigned frame, unsigned fps10)
{
    if(phase == KCT_BENCH_SHAPES)
        shapes(p, frame);
    else
        patterns(p, phase == KCT_BENCH_LINES, frame);

    box(p, 0, 0, 128, 24, ink);
    char label[20];
    snprintf(label, sizeof(label), "FPS %u.%u", fps10 / 10, fps10 % 10);
    text(p, 6, 5, label, 2, mint);
}

unsigned kct_bench_choose(int x, int y)
{
    if(y < 178 || y >= 238)
        return 0;
    if(x >= 20 && x < 232)
        return 1;
    if(x >= 248 && x < 460)
        return 2;
    return 0;
}

void kct_bench_menu(uint16_t *p, const kct_bench_result *result, unsigned mode)
{
    static const uint16_t spectrum[] = {0x57fa, 0x24bf, 0x733f, 0xb31f, 0xfc79, 0xfae8, 0xfe68, 0xa7e8};
    span(p, W * H, ink);
    for(int i = 0; i < 8; ++i)
        box(p, 60 * i, 0, 60, 5, spectrum[i]);
    if(!result)
    {
        text(p, 20, 22, "KCT   DISPLAY TEST   480 X 272", 2, mint);
        text(p, 20, 54, "RGB565 BENCHMARK", 4, 0xffff);
        text(p, 20, 103, "01 BLOCKS    02 LINES    03 SHAPES", 2, 0xc6db);
        text(p, 20, 142, "240 SECONDS   -   SELECT RENDERER", 2, gold);
    }
    else
    {
        char s[36];
        unsigned frames = 0;
        uint64_t elapsed = 0;
        const char *names[] = {"BLOCKS", "LINES", "SHAPES"};
        for(int i = 0; i < 3; ++i)
        {
            const unsigned rate = kct_bench_rate(result->frames[i], result->elapsed[i]);
            frames += result->frames[i];
            elapsed += result->elapsed[i];
            text(p, 20 + i * 153, 100, names[i], 2, 0xc6db);
            snprintf(s, sizeof(s), "%u.%u", rate / 10, rate % 10);
            text(p, 20 + i * 153, 124, s, 3, spectrum[i * 3]);
        }
        const unsigned avg = kct_bench_rate(frames, elapsed);
        snprintf(s, sizeof(s), "AVG %u.%u FPS", avg / 10, avg % 10);
        text(p, 20, 47, s, 4, 0xffff);
        text(p, 20, 16, mode == 1 ? "LVGL" : "NON-LVGL", 2, mint);
        const bool full = result->frames[0] >= KCT_BENCH_BLOCK_FRAMES && result->frames[1] >= KCT_BENCH_LINE_FRAMES;
        text(p, 180, 16, full ? "65536 COLOURS" : "INCOMPLETE PALETTE", 2, gold);
    }
    box(p, 20, 178, 212, 60, mint);
    box(p, 248, 178, 212, 60, gold);
    text(p, 91, 197, "LVGL", 3, ink);
    text(p, 283, 197, "NON-LVGL", 3, ink);
    text(p, 66, 249, "CAUTION  RAPID COLOUR CHANGES", 2, 0xfbb2);
}

// End of file.
