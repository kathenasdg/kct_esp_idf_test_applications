///
/// @file kct_guition_prism_game_test.c
///
/// @brief Native tests of game rules, timing and RGB565 artwork.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "kct_guition_prism_art.h"
#include "kct_guition_prism_game.h"

static uint16_t background[KCT_PRISM_BACKGROUND_PIXELS + 2u];
static uint16_t board[KCT_PRISM_ART_PIXELS + 2u];
static uint16_t preview[KCT_PRISM_PREVIEW_PIXELS + 2u];

static unsigned int cell_count(uint16_t mask)
{
    unsigned int count = 0u;
    while(mask != 0u)
    {
        count += mask & 1u;
        mask >>= 1u;
    }
    return count;
}

static void test_shapes(void)
{
    static const unsigned int counts[KCT_PRISM_SHAPES] = {3u, 3u, 4u, 4u, 4u, 5u, 5u, 5u};
    for(unsigned int kind = 0u; kind < KCT_PRISM_SHAPES; ++kind)
    {
        const kct_guition_prism_shape initial = kct_guition_prism_shape_at(kind, 0u);
        const kct_guition_prism_shape full_turn = kct_guition_prism_shape_at(kind, 4u);
        assert(initial.mask == full_turn.mask);
        for(unsigned int rotation = 0u; rotation < 4u; ++rotation)
        {
            const kct_guition_prism_shape shape = kct_guition_prism_shape_at(kind, rotation);
            assert(shape.width >= 1u && shape.width <= 4u && shape.height >= 1u && shape.height <= 4u);
            assert(cell_count(shape.mask) == counts[kind]);
            for(unsigned int x = 0u; x < 4u; ++x)
            {
                for(unsigned int y = 0u; y < 4u; ++y)
                {
                    if(x >= shape.width || y >= shape.height)
                    {
                        assert((shape.mask & (1u << (4u * y + x))) == 0u);
                    }
                }
            }
        }
    }
    assert(kct_guition_prism_shape_at(KCT_PRISM_SHAPES, 0u).mask == 0u);
}

static void test_bag(void)
{
    kct_guition_prism_game a, b;
    kct_guition_prism_initialize(&a, 123u, 0u);
    kct_guition_prism_initialize(&b, 123u, 0u);
    assert(a.phase == KCT_PRISM_READY && a.piece.kind == b.piece.kind);
    kct_guition_prism_toggle(&a, 0u);
    kct_guition_prism_toggle(&b, 0u);
    for(unsigned int round = 0u; round < 4u; ++round)
    {
        unsigned int seen = 0u;
        for(unsigned int index = 0u; index < KCT_PRISM_SHAPES; ++index)
        {
            assert(a.piece.kind == b.piece.kind);
            assert(memcmp(a.next, b.next, sizeof(a.next)) == 0);
            const unsigned int bit = 1u << a.piece.kind;
            assert((seen & bit) == 0u);
            seen |= bit;
            const uint8_t expected = a.next[0];
            assert(kct_guition_prism_action(&a, KCT_PRISM_DROP));
            assert(kct_guition_prism_action(&b, KCT_PRISM_DROP));
            // Clear the board manually so the test can consume complete bags.
            memset(a.cells, 0, sizeof(a.cells));
            memset(b.cells, 0, sizeof(b.cells));
            assert(a.piece.kind == expected);
        }
        assert(seen == (1u << KCT_PRISM_SHAPES) - 1u);
    }
}

static void test_controls(void)
{
    kct_guition_prism_game game;
    kct_guition_prism_initialize(&game, 1u, 0u);
    assert(!kct_guition_prism_action(&game, KCT_PRISM_LEFT));
    kct_guition_prism_toggle(&game, 0u);
    game.piece = (kct_guition_prism_piece){0u, 0u, 0, 2};
    assert(!kct_guition_prism_action(&game, KCT_PRISM_LEFT));
    assert(kct_guition_prism_action(&game, KCT_PRISM_RIGHT));
    assert(game.piece.x == 1);
    assert(kct_guition_prism_action(&game, KCT_PRISM_ROTATE_RIGHT));
    assert(game.piece.rotation == 1u);
    assert(kct_guition_prism_action(&game, KCT_PRISM_ROTATE_LEFT));
    assert(game.piece.rotation == 0u);
    game.piece = (kct_guition_prism_piece){0u, 1u, KCT_PRISM_COLUMNS - 1, 4};
    assert(kct_guition_prism_action(&game, KCT_PRISM_ROTATE_RIGHT));
    assert(game.piece.x == KCT_PRISM_COLUMNS - 3);
    game.piece = (kct_guition_prism_piece){0u, 0u, 3, 0};
    assert(kct_guition_prism_action(&game, KCT_PRISM_DOWN));
    assert(game.score == 1u && game.piece.y == 1);
    game.cells[5][4] = 1u;
    assert(kct_guition_prism_landing(&game) == 4);
    assert(kct_guition_prism_action(&game, KCT_PRISM_DROP));
    assert(game.cells[4][3] == 1u && game.cells[4][4] == 1u && game.cells[4][5] == 1u);
    assert(game.score == 7u && game.best == game.score);
}

static void test_rows(void)
{
    kct_guition_prism_game game;
    kct_guition_prism_initialize(&game, 7u, 0u);
    kct_guition_prism_toggle(&game, 0u);
    game.piece = (kct_guition_prism_piece){2u, 0u, 10, 13};
    for(unsigned int row = 13u; row < 15u; ++row)
    {
        memset(game.cells[row], 4, 10u);
    }
    game.cells[12][1] = 8u;
    assert(kct_guition_prism_action(&game, KCT_PRISM_DROP));
    assert(game.clear_mask == ((1u << 13u) | (1u << 14u)));
    assert(!kct_guition_prism_action(&game, KCT_PRISM_RIGHT));
    assert(kct_guition_prism_advance(&game, 100000u));
    assert(game.clear_mask != 0u && game.rows == 0u);
    assert(kct_guition_prism_advance(&game, 180000u));
    assert(game.clear_mask == 0u && game.rows == 2u);
    assert(game.cells[14][1] == 8u && game.cells[14][0] == 0u);
    assert(game.score == 600u && game.combo == 1u);

    memset(game.cells, 0, sizeof(game.cells));
    memset(game.cells[14], 2, 9u);
    game.piece = (kct_guition_prism_piece){0u, 0u, 9, 14};
    assert(kct_guition_prism_action(&game, KCT_PRISM_DROP));
    assert(kct_guition_prism_advance(&game, 360000u));
    assert(game.rows == 3u && game.combo == 2u && game.score == 800u);
    assert(kct_guition_prism_action(&game, KCT_PRISM_DROP));
    assert(game.combo == 0u);

    game.rows = 5u;
    assert(kct_guition_prism_level(&game) == 1u);
    game.rows = 6u;
    assert(kct_guition_prism_level(&game) == 2u);
    game.rows = UINT32_MAX;
    assert(kct_guition_prism_level(&game) == KCT_PRISM_MAX_LEVEL);
}

static void test_timing_and_replay(void)
{
    kct_guition_prism_game game;
    kct_guition_prism_initialize(&game, 8u, 0u);
    kct_guition_prism_toggle(&game, 0u);
    assert(!kct_guition_prism_advance(&game, 250000u));
    assert(!kct_guition_prism_advance(&game, 500000u));
    assert(!kct_guition_prism_advance(&game, 750000u));
    assert(kct_guition_prism_advance(&game, 820000u));
    assert(game.piece.y == 1);
    kct_guition_prism_toggle(&game, 820000u);
    assert(!kct_guition_prism_advance(&game, 5000000u));
    assert(game.phase == KCT_PRISM_PAUSED && game.piece.y == 1);
    kct_guition_prism_toggle(&game, 5000000u);
    assert(!kct_guition_prism_advance(&game, 6000000u)); // capped at 250 ms
    assert(game.piece.y == 1);

    game.piece = (kct_guition_prism_piece){0u, 0u, 0, KCT_PRISM_ROWS - 1};
    assert(!kct_guition_prism_advance(&game, 6250000u));
    assert(kct_guition_prism_advance(&game, 6350000u));
    assert(game.cells[KCT_PRISM_ROWS - 1][0] == 1u);

    // Block the next spawn, not the current falling piece.
    memset(game.cells, 0, sizeof(game.cells));
    memset(game.cells[0], 3, KCT_PRISM_COLUMNS);
    game.cells[0][0] = 0u; // not a complete row
    game.piece = (kct_guition_prism_piece){0u, 0u, 0, KCT_PRISM_ROWS - 1};
    game.score = game.best = 500u;
    assert(kct_guition_prism_action(&game, KCT_PRISM_DROP));
    assert(game.phase == KCT_PRISM_OVER);
    kct_guition_prism_toggle(&game, 6400000u);
    assert(game.phase == KCT_PRISM_RUNNING && game.score == 0u && game.best == 500u);
    for(unsigned int row = 0; row < KCT_PRISM_ROWS; ++row)
    {
        for(unsigned int col = 0; col < KCT_PRISM_COLUMNS; ++col)
        {
            assert(game.cells[row][col] == 0u);
        }
    }
}

static unsigned long hash_pixels(const uint16_t *pixels, size_t count)
{
    unsigned long hash = 0u;
    for(size_t index = 0; index < count; ++index)
    {
        hash = hash * 33u + pixels[index];
    }
    return hash;
}

static void test_background(void)
{
    background[0] = background[KCT_PRISM_BACKGROUND_PIXELS + 1u] = 0xbeefu;
    background[1] = 0x1234u;
    assert(!kct_guition_prism_draw_background(NULL, KCT_PRISM_BACKGROUND_PIXELS));
    assert(!kct_guition_prism_draw_background(background + 1, KCT_PRISM_BACKGROUND_PIXELS - 1u));
    assert(background[1] == 0x1234u);
    assert(kct_guition_prism_draw_background(background + 1, KCT_PRISM_BACKGROUND_PIXELS));
    const unsigned long hash = hash_pixels(background + 1, KCT_PRISM_BACKGROUND_PIXELS);
    assert(hash != 0u);
    // Compare three widely separated areas, plus the vertical gradient.
    const unsigned int middle_row = KCT_PRISM_BACKGROUND_HEIGHT / 2u * KCT_PRISM_BACKGROUND_WIDTH;
    const uint16_t left = background[1u + middle_row + 20u];
    const uint16_t middle = background[1u + middle_row + KCT_PRISM_BACKGROUND_WIDTH / 2u];
    const uint16_t right = background[1u + middle_row + KCT_PRISM_BACKGROUND_WIDTH - 20u];
    assert(left != middle && left != right && middle != right);
    assert(background[1u + 240u] !=
        background[1u + (KCT_PRISM_BACKGROUND_HEIGHT - 1u) * KCT_PRISM_BACKGROUND_WIDTH + 240u]);
    assert(kct_guition_prism_draw_background(background + 1, KCT_PRISM_BACKGROUND_PIXELS));
    assert(hash_pixels(background + 1, KCT_PRISM_BACKGROUND_PIXELS) == hash);
    assert(background[0] == 0xbeefu && background[KCT_PRISM_BACKGROUND_PIXELS + 1u] == 0xbeefu);
    assert(kct_guition_prism_mix(0x123456u, 0xfedcbau, 0u) == 0x123456u);
    assert(kct_guition_prism_mix(0x123456u, 0xfedcbau, 255u) == 0xfedcbau);
    assert(kct_guition_prism_mix(0x123456u, 0xfedcbau, 256u) == 0xfedcbau);
}

static void test_art(void)
{
    kct_guition_prism_game game;
    kct_guition_prism_initialize(&game, 25u, 0u);
    board[0] = board[KCT_PRISM_ART_PIXELS + 1u] = 0xbeefu;
    preview[0] = preview[KCT_PRISM_PREVIEW_PIXELS + 1u] = 0xbeefu;
    assert(!kct_guition_prism_draw_board(board + 1, KCT_PRISM_ART_PIXELS - 1u, &game));
    assert(!kct_guition_prism_draw_preview(preview + 1, KCT_PRISM_PREVIEW_PIXELS - 1u, &game));
    assert(!kct_guition_prism_draw_board(NULL, KCT_PRISM_ART_PIXELS, &game));
    assert(kct_guition_prism_draw_board(board + 1, KCT_PRISM_ART_PIXELS, &game));
    assert(kct_guition_prism_draw_preview(preview + 1, KCT_PRISM_PREVIEW_PIXELS, &game));
    const unsigned long initial = hash_pixels(board + 1, KCT_PRISM_ART_PIXELS);
    kct_guition_prism_toggle(&game, 0u);
    assert(kct_guition_prism_action(&game, KCT_PRISM_LEFT));
    assert(kct_guition_prism_draw_board(board + 1, KCT_PRISM_ART_PIXELS, &game));
    assert(hash_pixels(board + 1, KCT_PRISM_ART_PIXELS) != initial);
    memset(game.cells[14], 3, KCT_PRISM_COLUMNS);
    game.clear_mask = 1u << 14u;
    assert(kct_guition_prism_draw_board(board + 1, KCT_PRISM_ART_PIXELS, &game));
    const unsigned long flash = hash_pixels(board + 1, KCT_PRISM_ART_PIXELS);
    game.clear_microseconds = 100000u;
    assert(kct_guition_prism_draw_board(board + 1, KCT_PRISM_ART_PIXELS, &game));
    assert(hash_pixels(board + 1, KCT_PRISM_ART_PIXELS) != flash);
    assert(board[0] == 0xbeefu && board[KCT_PRISM_ART_PIXELS + 1u] == 0xbeefu);
    assert(preview[0] == 0xbeefu && preview[KCT_PRISM_PREVIEW_PIXELS + 1u] == 0xbeefu);
}

static void test_stress(void)
{
    kct_guition_prism_game game;
    uint32_t rng = 1u;
    uint64_t now = 0u;
    kct_guition_prism_initialize(&game, 42u, now);
    kct_guition_prism_toggle(&game, now);
    for(unsigned int index = 0u; index < 50000u; ++index)
    {
        rng = rng * 1664525u + 1013904223u;
        const unsigned int action = (rng >> 16u) % (KCT_PRISM_CONTROL_COUNT + 2u);
        if(game.phase == KCT_PRISM_OVER)
        {
            kct_guition_prism_toggle(&game, now);
        }
        if(action < KCT_PRISM_CONTROL_COUNT)
        {
            (void)kct_guition_prism_action(&game, (kct_guition_prism_control)action);
        }
        now += (rng % 200000u) + 1u;
        (void)kct_guition_prism_advance(&game, now);
        assert(game.best >= game.score);
        assert(game.next[0] < KCT_PRISM_SHAPES && game.next[1] < KCT_PRISM_SHAPES);
        if(game.phase == KCT_PRISM_RUNNING && game.clear_mask == 0u)
        {
            assert(kct_guition_prism_fits(&game, game.piece));
        }
        for(unsigned int y = 0u; y < KCT_PRISM_ROWS; ++y)
        {
            for(unsigned int x = 0u; x < KCT_PRISM_COLUMNS; ++x)
            {
                assert(game.cells[y][x] <= KCT_PRISM_SHAPES);
            }
        }
    }
}

int main(void)
{
    test_shapes();
    test_bag();
    test_controls();
    test_rows();
    test_timing_and_replay();
    test_background();
    test_art();
    test_stress();
    puts(
        "PASS: Prism Drop shapes, shuffled bags, controls, timing, row clears, replay, artwork and 50,000-step stress test.");
    return 0;
}

// End of file.
