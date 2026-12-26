///
/// @file kct_guition_coconut_scene_test.c
///
/// @brief Native regression tests for coconut shy mechanics, touch and rendering.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kct_guition_coconut_scene.h"

static uint16_t incremental_pixels[KCT_COCONUT_WIDTH * KCT_COCONUT_HEIGHT];
static uint16_t reference_pixels[KCT_COCONUT_WIDTH * KCT_COCONUT_HEIGHT];
static uint16_t tile_pixels[KCT_COCONUT_BUFFER_PIXELS];

static void kct_unit_test_check(bool condition, const char *description)
{
    if(!condition)
    {
        fprintf(stderr, "FAIL: %s\n", description);
        exit(EXIT_FAILURE);
    }
}

/// @brief Compare every transmitted dirty tile against a fresh full-screen render.
static void kct_guition_coconut_check_render(kct_guition_coconut_scene *scene)
{
    kct_guition_coconut_rectangle rectangle = {0};
    unsigned int rectangles = 0u;
    while(kct_guition_coconut_scene_next_dirty(scene, &rectangle))
    {
        kct_unit_test_check(++rectangles <= KCT_COCONUT_TILE_ROWS * KCT_COCONUT_TILE_COLUMNS,
            "dirty queue terminates");
        kct_unit_test_check(kct_guition_coconut_scene_render(scene, &rectangle, tile_pixels,
            KCT_COCONUT_BUFFER_PIXELS), "render tile");
        const size_t width = (size_t)(rectangle.x_end - rectangle.x_start);
        for(int y = rectangle.y_start; y < rectangle.y_end; y++)
        {
            memcpy(&incremental_pixels[y * KCT_COCONUT_WIDTH + rectangle.x_start],
                &tile_pixels[(size_t)(y - rectangle.y_start) * width], width * sizeof(uint16_t));
        }
        kct_guition_coconut_scene_clear_dirty(scene, &rectangle);
    }

    const kct_guition_coconut_rectangle full = {0, 0, KCT_COCONUT_WIDTH, KCT_COCONUT_HEIGHT};
    kct_unit_test_check(kct_guition_coconut_scene_render(scene, &full, reference_pixels,
        sizeof(reference_pixels) / sizeof(reference_pixels[0])), "render reference");
    for(size_t i = 0u; i < sizeof(reference_pixels) / sizeof(reference_pixels[0]); i++)
    {
        if(incremental_pixels[i] != reference_pixels[i])
        {
            fprintf(stderr, "Pixel mismatch at (%zu,%zu), phase %d\n", i % KCT_COCONUT_WIDTH,
                i / KCT_COCONUT_WIDTH, (int)scene->phase);
            exit(EXIT_FAILURE);
        }
    }
}

static void kct_guition_coconut_aim(kct_guition_coconut_scene *scene, int x, int y, uint64_t now)
{
    kct_guition_coconut_scene_touch(scene, true, (uint16_t)x, (uint16_t)y, now);
    kct_guition_coconut_scene_touch(scene, false, 0u, 0u, now + 1000u);
}

static void kct_guition_coconut_hold(kct_guition_coconut_scene *scene, uint64_t now,
    uint64_t duration)
{
    kct_guition_coconut_scene_touch(scene, true, 410u, 250u, now);
    kct_unit_test_check(scene->phase == KCT_COCONUT_CHARGING, "begin charging");
    kct_guition_coconut_scene_touch(scene, false, 0u, 0u, now + duration);
    kct_unit_test_check(scene->phase == KCT_COCONUT_FLIGHT, "release launches once");
}

static int kct_guition_coconut_target_x_at(uint64_t now, unsigned int index)
{
    const uint64_t half_period = 800000u;
    const int amplitude = 12;
    const uint64_t phase = (now + (uint64_t)index * 170000u) % (2u * half_period);
    int offset = 0;
    if(phase < half_period)
    {
        offset = -amplitude + (int)(phase * (uint64_t)(2 * amplitude) / half_period);
    }
    else
    {
        offset = amplitude - (int)((phase - half_period) * (uint64_t)(2 * amplitude) / half_period);
    }

    return KCT_COCONUT_TARGET_FIRST_X + (int)index * KCT_COCONUT_TARGET_SPACING + offset;
}

static void kct_guition_coconut_test_touch_power(void)
{
    kct_guition_coconut_scene scene;
    kct_guition_coconut_scene_initialize(&scene, 0u);
    const int default_aim_x = scene.aim_x;
    const int default_aim_y = scene.aim_y;
    kct_guition_coconut_aim(&scene, 10, 10, 1000u);
    kct_unit_test_check(scene.aim_x == default_aim_x && scene.aim_y == default_aim_y,
        "ignore unrelated touch");
    kct_guition_coconut_scene_touch(&scene, true, 210u, 158u, 3000u);
    kct_unit_test_check(scene.aim_x < 0 && scene.aim_y < 0, "aim left");
    kct_guition_coconut_scene_touch(&scene, true, 270u, 158u, 4000u);
    kct_unit_test_check(scene.aim_x > 0, "drag aim right");
    kct_guition_coconut_scene_touch(&scene, false, 0u, 0u, 5000u);
    kct_guition_coconut_scene_touch(&scene, true, 410u, 250u, 10000u);
    kct_guition_coconut_scene_advance(&scene, 510000u);
    kct_unit_test_check(scene.power == 50u, "power rises to 50 percent");
    kct_guition_coconut_scene_touch(&scene, true, 410u, 250u, 1010000u);
    kct_unit_test_check(scene.power == 100u, "held touch does not restart charge");
    kct_guition_coconut_scene_advance(&scene, 1510000u);
    kct_unit_test_check(scene.power == 50u, "power falls to 50 percent");
    kct_guition_coconut_scene_advance(&scene, 2010000u);
    kct_unit_test_check(scene.power == 0u, "power cycles");
    kct_guition_coconut_scene_touch(&scene, false, 0u, 0u, 2810000u);
    kct_unit_test_check(scene.power == 80u && scene.phase == KCT_COCONUT_FLIGHT,
        "release samples actual timer");
    kct_unit_test_check(scene.target_x > 240, "right aim determines trajectory");
    kct_guition_coconut_scene_touch(&scene, false, 0u, 0u, 2820000u);
    kct_unit_test_check(scene.attempts == 0u, "attempt not counted until crossing");
}

/// @brief Aim freely towards the current centre of one moving coconut.
static void kct_guition_coconut_aim_target(kct_guition_coconut_scene *scene, unsigned int index,
    uint64_t now)
{
    kct_guition_coconut_scene_advance(scene, now);
    const int dx = kct_guition_coconut_target_x_at(now, index) - KCT_COCONUT_BALL_X;
    const int dy = KCT_COCONUT_TARGET_Y - KCT_COCONUT_BALL_Y;
    int length = 1;
    while(length * length < dx * dx + dy * dy)
    {
        length++;
    }

    kct_guition_coconut_aim(scene, KCT_COCONUT_BALL_X + dx * 90 / length,
        KCT_COCONUT_BALL_Y + dy * 90 / length, now);
}

static void kct_guition_coconut_test_outcomes(void)
{
    kct_guition_coconut_scene scene;
    kct_guition_coconut_scene_initialize(&scene, 0u);
    kct_guition_coconut_hold(&scene, 1000u, 100000u);
    kct_guition_coconut_scene_advance(&scene, 2000000u);
    kct_unit_test_check(scene.outcome == KCT_COCONUT_SHORT && scene.score == 0u, "short throw");

    kct_guition_coconut_scene_initialize(&scene, 0u);
    kct_guition_coconut_aim(&scene, 380, 140, 1000u);
    kct_guition_coconut_hold(&scene, 10000u, 1000000u);
    kct_guition_coconut_scene_advance(&scene, 2000000u);
    kct_unit_test_check(scene.outcome == KCT_COCONUT_MISS && scene.score == 0u,
        "free aim can still miss completely");

    kct_guition_coconut_scene_initialize(&scene, 0u);
    kct_guition_coconut_aim_target(&scene, 3u, 1000u);
    kct_guition_coconut_hold(&scene, 10000u, 350000u);
    kct_guition_coconut_scene_advance(&scene, 2000000u);
    kct_unit_test_check(scene.outcome == KCT_COCONUT_WEAK && !scene.knocked_down[3],
        "weak contact leaves coconut standing");

    kct_guition_coconut_scene_initialize(&scene, 0u);
    const int first_position = scene.target_positions[0];
    kct_guition_coconut_scene_advance(&scene, 400000u);
    kct_unit_test_check(scene.target_positions[0] != first_position, "coconuts move over time");

    // Every one of the eight targets must be reachable by a full-power throw.
    for(unsigned int index = 0u; index < KCT_COCONUT_TARGETS; index++)
    {
        kct_guition_coconut_scene_initialize(&scene, 0u);
        kct_guition_coconut_aim_target(&scene, index, 1000u);
        kct_guition_coconut_hold(&scene, 10000u, 1000000u);
        kct_guition_coconut_scene_advance(&scene, 2000000u);
        kct_unit_test_check(scene.outcome == KCT_COCONUT_HIT && scene.score == 1u &&
            scene.knocked_down[index], "aim can hit each coconut");
        for(unsigned int other = 0u; other < KCT_COCONUT_TARGETS; other++)
        {
            kct_unit_test_check(scene.knocked_down[other] == (other == index),
            "one coconut per shot");
        }
    }
}

/// @brief Complete three throws, comparing incremental and full-screen rendering.
static void kct_guition_coconut_test_round(void)
{
    kct_guition_coconut_scene scene;
    uint64_t now = 100000u;
    kct_guition_coconut_scene_initialize(&scene, now);
    kct_guition_coconut_check_render(&scene);
    const unsigned int targets[] = {0u, 0u, 7u};

    for(unsigned int shot = 0u; shot < KCT_COCONUT_SHOTS; shot++)
    {
        kct_unit_test_check(scene.phase == KCT_COCONUT_READY, "ready for next ball");
        kct_guition_coconut_aim_target(&scene, targets[shot], now + 1000u);
        kct_guition_coconut_check_render(&scene);
        now += 10000u;
        kct_guition_coconut_scene_touch(&scene, true, 410u, 250u, now);

        for(unsigned int step = 1u; step <= 20u; step++)
        {
            kct_guition_coconut_scene_advance(&scene, now + step * 50000u);
            kct_guition_coconut_check_render(&scene);
        }

        now += 1000000u;
        kct_guition_coconut_scene_touch(&scene, false, 0u, 0u, now);
        kct_guition_coconut_check_render(&scene);
        const uint64_t launch = now;

        while(scene.phase == KCT_COCONUT_FLIGHT)
        {
            now += 16667u;
            kct_unit_test_check(now - launch < 1500000u, "flight terminates");
            kct_guition_coconut_scene_advance(&scene, now);
            kct_guition_coconut_check_render(&scene);
        }

        kct_unit_test_check(scene.phase == KCT_COCONUT_RESULT && scene.attempts == shot + 1u,
            "exactly one attempt recorded");
        kct_unit_test_check(scene.outcome == (shot == 1u ? KCT_COCONUT_MISS : KCT_COCONUT_HIT),
            "fallen coconut cannot be scored twice");
        // Exercise every part of the fall animation and ignore presses during the result.
        kct_guition_coconut_scene_touch(&scene, true, 410u, 250u, now + 1000u);
        for(unsigned int step = 1u; step <= 26u; step++)
        {
            kct_guition_coconut_scene_advance(&scene, now + step * 50000u);
            kct_guition_coconut_check_render(&scene);
        }

        now += 1300000u;
        kct_guition_coconut_scene_touch(&scene, true, 410u, 250u, now + 1000u);
        kct_unit_test_check(scene.phase != KCT_COCONUT_CHARGING, "held touch cannot fire again");
        now += 2000u;
        kct_guition_coconut_scene_touch(&scene, false, 0u, 0u, now);
    }

    kct_unit_test_check(scene.phase == KCT_COCONUT_FINISHED && scene.attempts == 3u &&
        scene.score == 2u && scene.knocked_down[0] && scene.knocked_down[7],
        "three-ball round ends");
    kct_guition_coconut_scene_advance(&scene, now + 5000000u);
    kct_unit_test_check(scene.attempts == 3u, "no fourth attempt");
    now += 5000000u;
    kct_guition_coconut_scene_touch(&scene, true, 410u, 250u, now + 1000u);
    kct_guition_coconut_check_render(&scene);
    kct_unit_test_check(scene.phase == KCT_COCONUT_READY && scene.attempts == 0u &&
        scene.score == 0u, "replay clears score and attempts");

    for(unsigned int index = 0u; index < KCT_COCONUT_TARGETS; index++)
    {
        kct_unit_test_check(!scene.knocked_down[index], "replay restores all coconuts");
    }

    kct_guition_coconut_scene_touch(&scene, false, 0u, 0u, now + 2000u);
    kct_unit_test_check(scene.phase == KCT_COCONUT_READY, "replay release does not throw");
}

/// @brief Three different targets yield a perfect round.
static void kct_guition_coconut_test_perfect_round(void)
{
    kct_guition_coconut_scene scene;
    uint64_t now = 0u;
    kct_guition_coconut_scene_initialize(&scene, now);
    for(unsigned int index = 0u; index < KCT_COCONUT_SHOTS; index++)
    {
        kct_guition_coconut_aim_target(&scene, index + 2u, now + 1000u);
        kct_guition_coconut_hold(&scene, now + 10000u, 1000000u);
        now += 2000000u;
        kct_guition_coconut_scene_advance(&scene, now);
        kct_unit_test_check(scene.outcome == KCT_COCONUT_HIT, "perfect round hit");
        now += 1200000u;
        kct_guition_coconut_scene_advance(&scene, now);
    }

    kct_unit_test_check(scene.phase == KCT_COCONUT_FINISHED && scene.score == 3u,
        "perfect score three of three");
}

static void kct_guition_coconut_test_fps_and_bounds(void)
{
    kct_guition_coconut_scene scene;
    kct_guition_coconut_scene_initialize(&scene, 100u);

    for(int frame = 0; frame < 60; frame++)
    {
        kct_guition_coconut_scene_frame_completed(&scene);
    }

    kct_unit_test_check(!kct_guition_coconut_scene_update_fps(&scene, 999999u), "wait full second");
    kct_unit_test_check(kct_guition_coconut_scene_update_fps(&scene, 1000100u) &&
        scene.frames_per_second == 60u, "measure FPS");
    kct_unit_test_check(kct_guition_coconut_scene_update_fps(&scene, 0u) &&
        scene.frames_per_second == 0u, "clock rollback resets FPS");
    const kct_guition_coconut_rectangle invalid = {-1, 0, 1, 1};
    const kct_guition_coconut_rectangle valid = {0, 0, 32, 16};
    kct_unit_test_check(!kct_guition_coconut_scene_render(&scene, &invalid, tile_pixels,
        KCT_COCONUT_BUFFER_PIXELS), "reject outside screen");
    kct_unit_test_check(!kct_guition_coconut_scene_render(&scene, &valid, tile_pixels, 511u),
        "reject undersized buffer");
}

int main(void)
{
    kct_guition_coconut_test_touch_power();
    kct_guition_coconut_test_outcomes();
    kct_guition_coconut_test_round();
    kct_guition_coconut_test_perfect_round();
    kct_guition_coconut_test_fps_and_bounds();
    printf("PASS: coconut shy aim, moving targets, three-shot, replay, dirty rendering and FPS.\n");

    return EXIT_SUCCESS;
}

// End of file.
