///
/// @file kct_guition_escapism_game_test.c
///
/// @brief Native collision, timing, progression and background tests.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "kct_guition_escapism_art.h"
#include "kct_guition_escapism_game.h"

static uint16_t background[KCT_ESCAPISM_ART_PIXELS + 2u];

static unsigned int count_bricks(const kct_guition_escapism_game *game)
{
    unsigned int count = 0u;
    for(unsigned int row = 0u; row < KCT_ESCAPISM_ROWS; ++row)
    {
        for(unsigned int column = 0u; column < KCT_ESCAPISM_COLUMNS; ++column)
        {
            assert(game->bricks[row][column] <= 3u);
            count += game->bricks[row][column] != 0u;
        }
    }
    return count;
}

static void test_sectors(void)
{
    kct_guition_escapism_game game;
    kct_guition_escapism_initialize(&game, 0u);
    assert(game.phase == KCT_ESCAPISM_SERVE && game.sector == 1u && game.lives == KCT_ESCAPISM_LIVES);
    uint8_t previous[KCT_ESCAPISM_ROWS][KCT_ESCAPISM_COLUMNS] = {{0}};
    for(unsigned int level = 1u; level <= KCT_ESCAPISM_SECTORS; ++level)
    {
        assert(game.sector == level);
        assert(game.remaining == count_bricks(&game) && game.remaining > 20u);
        assert(memcmp(previous, game.bricks, sizeof(previous)) != 0);
        assert(strlen(kct_guition_escapism_sector_name(level)) > 0u);
        unsigned int reinforced = 0u, heavy = 0u;
        for(unsigned int row = 0u; row < KCT_ESCAPISM_ROWS; ++row)
        {
            for(unsigned int column = 0u; column < KCT_ESCAPISM_COLUMNS; ++column)
            {
                const kct_guition_escapism_rectangle rect = kct_guition_escapism_brick_rectangle(row, column);
                assert(rect.x >= 0 && rect.y >= 0 && rect.x + rect.width < KCT_ESCAPISM_WIDTH);
                assert(rect.y + rect.height < KCT_ESCAPISM_PADDLE_Y);
                reinforced += game.bricks[row][column] > 1u;
                heavy += game.bricks[row][column] == 3u;
            }
        }
        assert((reinforced != 0u) == (level >= 2u));
        assert((heavy != 0u) == (level == KCT_ESCAPISM_SECTORS));
        memcpy(previous, game.bricks, sizeof(previous));
        if(level < KCT_ESCAPISM_SECTORS)
        {
            game.phase = KCT_ESCAPISM_NEXT;
            kct_guition_escapism_action(&game, 0u);
            assert(game.phase == KCT_ESCAPISM_SERVE);
        }
    }
}

static void test_serve_timing(void)
{
    kct_guition_escapism_game game;
    kct_guition_escapism_initialize(&game, 1000u);
    kct_guition_escapism_steer(&game, -1000.0f);
    assert(game.paddle_x == 40.0f && game.ball_x == game.paddle_x);
    kct_guition_escapism_steer(&game, 1000.0f);
    assert(game.paddle_x == KCT_ESCAPISM_WIDTH - 40.0f);
    kct_guition_escapism_action(&game, 2000u);
    assert(game.phase == KCT_ESCAPISM_PLAYING && game.velocity_y < 0.0f && game.velocity_x != 0.0f);
    const float initial_y = game.ball_y;
    assert(!kct_guition_escapism_advance(&game, 6999u));
    assert(kct_guition_escapism_advance(&game, 7000u));
    assert(game.ball_y < initial_y);
    kct_guition_escapism_action(&game, 7000u);
    const float paused_y = game.ball_y;
    assert(!kct_guition_escapism_advance(&game, 10000000u));
    assert(game.phase == KCT_ESCAPISM_PAUSED && game.ball_y == paused_y);
    const float old_target = game.target_x;
    kct_guition_escapism_steer(&game, 0.0f);
    assert(game.target_x == old_target);
    kct_guition_escapism_action(&game, 10000000u);
    assert(kct_guition_escapism_advance(&game, 11000000u));
    assert(paused_y - game.ball_y <= 15.1f); // no more than 100 ms catch-up
    kct_guition_escapism_steer(&game, 200.0f);
    const float old_paddle = game.paddle_x;
    assert(kct_guition_escapism_advance(&game, 11005000u));
    assert(game.paddle_x < old_paddle && game.paddle_x > game.target_x);
}

static void prepare(kct_guition_escapism_game *game)
{
    kct_guition_escapism_initialize(game, 0u);
    kct_guition_escapism_action(game, 0u);
    game->ball_x = KCT_ESCAPISM_WIDTH / 2.0f;
    game->ball_y = 130.0f;
    game->velocity_x = 60.0f;
    game->velocity_y = -140.0f;
}

static void test_walls_and_paddle(void)
{
    kct_guition_escapism_game game;
    prepare(&game);
    game.ball_x = 6.10f;
    game.velocity_x = -100.0f;
    assert(kct_guition_escapism_advance(&game, 5000u));
    assert(game.ball_x == 6.0f && game.velocity_x > 0.0f);

    game.ball_x = KCT_ESCAPISM_WIDTH - 6.1f;
    game.velocity_x = 100.0f;
    assert(kct_guition_escapism_advance(&game, 10000u));
    assert(game.ball_x == KCT_ESCAPISM_WIDTH - 6.0f && game.velocity_x < 0.0f);

    game.ball_x = KCT_ESCAPISM_WIDTH / 2.0f;
    game.ball_y = 6.1f;
    game.velocity_y = -140.0f;
    assert(kct_guition_escapism_advance(&game, 15000u));
    assert(game.ball_y == 6.0f && game.velocity_y > 0.0f);

    game.ball_x = game.paddle_x + 26.0f;
    game.ball_y = KCT_ESCAPISM_PADDLE_Y - KCT_ESCAPISM_BALL_RADIUS - 0.5f;
    game.velocity_y = 150.0f;
    game.velocity_x = -20.0f;
    game.chain = 3u;
    assert(kct_guition_escapism_advance(&game, 20000u));
    assert(game.ball_y < KCT_ESCAPISM_PADDLE_Y - KCT_ESCAPISM_BALL_RADIUS);
    assert(game.velocity_x > 0.0f && game.velocity_y < 0.0f && game.chain == 0u);
}

static void hit_from_below(kct_guition_escapism_game *game, unsigned int row, unsigned int column,
    uint64_t now)
{
    const kct_guition_escapism_rectangle rect = kct_guition_escapism_brick_rectangle(row, column);
    game->ball_x = rect.x + rect.width / 2.0f;
    game->ball_y = rect.y + rect.height + KCT_ESCAPISM_BALL_RADIUS + 0.3f;
    game->velocity_x = 20.0f;
    game->velocity_y = -170.0f;
    assert(kct_guition_escapism_advance(game, now));
    assert(game->velocity_y > 0.0f);
}

static void test_bricks_and_progression(void)
{
    kct_guition_escapism_game game;
    prepare(&game);
    memset(game.bricks, 0, sizeof(game.bricks));
    game.sector = 2u;
    game.bricks[3][4] = 2u;
    game.bricks[0][0] = 1u;
    game.remaining = game.initial_bricks = 2u;

    hit_from_below(&game, 3u, 4u, 5000u);
    assert(game.bricks[3][4] == 1u && game.remaining == 2u && game.score == 30u);
    assert(kct_guition_escapism_advance(&game, 10000u));
    assert(game.bricks[3][4] == 1u && game.score == 30u);
    hit_from_below(&game, 3u, 4u, 15000u);
    assert(game.bricks[3][4] == 0u && game.remaining == 1u && game.chain == 1u && game.score == 150u);

    // Sweep horizontally across a brick's left edge, including the score
    // and sector-clear bonus for destroying the final brick.
    const kct_guition_escapism_rectangle rect = kct_guition_escapism_brick_rectangle(0u, 0u);
    game.ball_x = rect.x - KCT_ESCAPISM_BALL_RADIUS - 0.2f;
    game.ball_y = rect.y + rect.height / 2.0f;
    game.velocity_x = 170.0f;
    game.velocity_y = 20.0f;
    assert(kct_guition_escapism_advance(&game, 20000u));
    assert(game.velocity_x < 0.0f && game.remaining == 0u && game.phase == KCT_ESCAPISM_NEXT);
    assert(game.score == 1280u && game.best == game.score);
    const unsigned int lives = game.lives;
    kct_guition_escapism_action(&game, 20000u);
    assert(game.sector == 3u && game.phase == KCT_ESCAPISM_SERVE && game.lives == lives);
    assert(count_bricks(&game) == game.remaining);

    game.sector = KCT_ESCAPISM_SECTORS;
    memset(game.bricks, 0, sizeof(game.bricks));
    game.bricks[4][3] = 1u;
    game.remaining = game.initial_bricks = 1u;
    kct_guition_escapism_action(&game, 20000u);
    hit_from_below(&game, 4u, 3u, 25000u);
    assert(game.phase == KCT_ESCAPISM_COMPLETE);
    const uint32_t best = game.best;
    kct_guition_escapism_action(&game, 25000u);
    assert(game.phase == KCT_ESCAPISM_SERVE && game.sector == 1u && game.score == 0u && game.best == best);
}

static void test_misses(void)
{
    kct_guition_escapism_game game;
    prepare(&game);
    const unsigned int initial = game.remaining;
    game.score = game.best = 420u;
    for(unsigned int index = 0u; index < KCT_ESCAPISM_LIVES; ++index)
    {
        const uint64_t now = (uint64_t)(index + 1u) * 5000u;
        game.ball_x = 8.0f;
        game.ball_y = KCT_ESCAPISM_HEIGHT + KCT_ESCAPISM_BALL_RADIUS - 0.2f;
        game.velocity_x = 0.0f;
        game.velocity_y = 180.0f;
        assert(kct_guition_escapism_advance(&game, now));
        assert(game.lives == KCT_ESCAPISM_LIVES - index - 1u && game.remaining == initial);
        if(game.lives != 0u)
        {
            assert(game.phase == KCT_ESCAPISM_SERVE);
            kct_guition_escapism_action(&game, now);
        }
    }
    assert(game.phase == KCT_ESCAPISM_GAME_OVER);
    kct_guition_escapism_action(&game, 20000u);
    assert(game.lives == KCT_ESCAPISM_LIVES && game.score == 0u && game.best == 420u);
}

static unsigned long hash_pixels(const uint16_t *pixels, size_t count)
{
    unsigned long hash = 0u;
    for(size_t index = 0u; index < count; ++index)
    {
        hash = 33u * hash + pixels[index];
    }
    return hash;
}

static void test_background(void)
{
    background[0] = background[KCT_ESCAPISM_ART_PIXELS + 1u] = 0xfaceu;
    assert(!kct_guition_escapism_draw_background(background + 1, KCT_ESCAPISM_ART_PIXELS - 1u, 1u));
    assert(!kct_guition_escapism_draw_background(background + 1, KCT_ESCAPISM_ART_PIXELS, 0u));
    assert(!kct_guition_escapism_draw_background(NULL, KCT_ESCAPISM_ART_PIXELS, 1u));
    unsigned long previous = 0u;
    for(unsigned int sector = 1u; sector <= KCT_ESCAPISM_SECTORS; ++sector)
    {
        assert(kct_guition_escapism_draw_background(background + 1, KCT_ESCAPISM_ART_PIXELS, sector));
        const unsigned long hash = hash_pixels(background + 1, KCT_ESCAPISM_ART_PIXELS);
        assert(hash != previous);
        previous = hash;
    }
    assert(background[0] == 0xfaceu && background[KCT_ESCAPISM_ART_PIXELS + 1u] == 0xfaceu);
    assert(kct_guition_escapism_mix(0x123456u, 0xabcdefu, 0u) == 0x123456u);
    assert(kct_guition_escapism_mix(0x123456u, 0xabcdefu, 255u) == 0xabcdefu);
}

static void test_stress(void)
{
    kct_guition_escapism_game game;
    kct_guition_escapism_initialize(&game, 0u);
    uint64_t now = 0u;
    uint32_t rng = 17u;
    unsigned int clears = 0u, losses = 0u;
    for(unsigned int index = 0u; index < 100000u; ++index)
    {
        rng = rng * 1664525u + 1013904223u;
        if(game.phase != KCT_ESCAPISM_PLAYING)
        {
            clears += game.phase == KCT_ESCAPISM_NEXT || game.phase == KCT_ESCAPISM_COMPLETE;
            losses += game.phase == KCT_ESCAPISM_GAME_OVER;
            kct_guition_escapism_action(&game, now);
        }
        if(index % 13u == 0u)
        {
            kct_guition_escapism_steer(&game, game.ball_x + (float)((int)((rng >> 16u) % 51u) - 25));
        }
        now += KCT_ESCAPISM_STEP_US;
        (void)kct_guition_escapism_advance(&game, now);
        assert(game.remaining == count_bricks(&game));
        assert(game.best >= game.score && game.lives <= KCT_ESCAPISM_LIVES);
        assert(isfinite(game.ball_x) && isfinite(game.ball_y));
        assert(game.paddle_x >= 40.0f && game.paddle_x <= KCT_ESCAPISM_WIDTH - 40.0f);
        if(game.phase == KCT_ESCAPISM_PLAYING)
        {
            assert(game.ball_x >= 5.99f && game.ball_x <= KCT_ESCAPISM_WIDTH - 5.99f);
            assert(game.ball_y >= 5.99f && game.ball_y <= KCT_ESCAPISM_HEIGHT + KCT_ESCAPISM_BALL_RADIUS);
            const float speed = sqrtf(game.velocity_x * game.velocity_x + game.velocity_y * game.velocity_y);
            assert(speed >= 149.0f && speed <= 271.0f);
            // A live ball must not remain embedded in a surviving brick.
            for(unsigned int row = 0u; row < KCT_ESCAPISM_ROWS; ++row)
            {
                for(unsigned int column = 0u; column < KCT_ESCAPISM_COLUMNS; ++column)
                {
                    if(game.bricks[row][column] == 0u)
                    {
                        continue;
                    }
                    const kct_guition_escapism_rectangle rect =
                        kct_guition_escapism_brick_rectangle(row, column);
                    const float radius = KCT_ESCAPISM_BALL_RADIUS - 0.01f;
                    assert(game.ball_x + radius <= rect.x || game.ball_x - radius >= rect.x + rect.width ||
                        game.ball_y + radius <= rect.y || game.ball_y - radius >= rect.y + rect.height);
                }
            }
        }
    }
    assert(game.best > 1000u);
    printf("Stress: sector clears %u; game over %u; best %lu.\n", clears, losses, (unsigned long)game.best);
}

int main(void)
{
    test_sectors();
    test_serve_timing();
    test_walls_and_paddle();
    test_bricks_and_progression();
    test_misses();
    test_background();
    test_stress();
    puts("PASS: Escapism sectors, collision, scoring, timing, replay, RGB565 art and 100,000-step stress.");
    return 0;
}

// End of file.
