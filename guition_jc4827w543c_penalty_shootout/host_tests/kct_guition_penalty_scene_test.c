///
/// @file kct_guition_penalty_scene_test.c
///
/// @brief Native regression tests for penalty mechanics, touch and rendering.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kct_guition_penalty_scene.h"

static uint16_t incremental_pixels[KCT_PENALTY_WIDTH * KCT_PENALTY_HEIGHT];
static uint16_t reference_pixels[KCT_PENALTY_WIDTH * KCT_PENALTY_HEIGHT];
static uint16_t tile_pixels[KCT_PENALTY_BUFFER_PIXELS];

static void kct_unit_test_check(bool condition, const char *description)
{
    if(!condition)
    {
        fprintf(stderr, "FAIL: %s\n", description);
        exit(EXIT_FAILURE);
    }
}

/// @brief Compare every transmitted dirty tile against a fresh full-screen render.
static void kct_guition_penalty_check_render(kct_guition_penalty_scene *scene)
{
    kct_guition_penalty_rectangle rectangle = {0};
    unsigned int rectangles = 0u;
    while(kct_guition_penalty_scene_next_dirty(scene, &rectangle))
    {
        kct_unit_test_check(++rectangles <= KCT_PENALTY_TILE_ROWS * KCT_PENALTY_TILE_COLUMNS, "dirty queue terminates");
        kct_unit_test_check(kct_guition_penalty_scene_render(scene, &rectangle, tile_pixels, KCT_PENALTY_BUFFER_PIXELS),
            "render tile");
        const size_t width = (size_t)(rectangle.x_end - rectangle.x_start);
        for(int y = rectangle.y_start; y < rectangle.y_end; y++)
        {
            memcpy(&incremental_pixels[y * KCT_PENALTY_WIDTH + rectangle.x_start],
                &tile_pixels[(size_t)(y - rectangle.y_start) * width], width * sizeof(uint16_t));
        }
        kct_guition_penalty_scene_clear_dirty(scene, &rectangle);
    }
    const kct_guition_penalty_rectangle full = {0, 0, KCT_PENALTY_WIDTH, KCT_PENALTY_HEIGHT};
    kct_unit_test_check(kct_guition_penalty_scene_render(scene, &full, reference_pixels,
                            sizeof(reference_pixels) / sizeof(reference_pixels[0])),
        "render reference");
    for(size_t i = 0u; i < sizeof(reference_pixels) / sizeof(reference_pixels[0]); i++)
    {
        if(incremental_pixels[i] != reference_pixels[i])
        {
            fprintf(stderr, "Pixel mismatch at (%zu,%zu), phase %d\n", i % KCT_PENALTY_WIDTH, i / KCT_PENALTY_WIDTH,
                (int)scene->phase);
            exit(EXIT_FAILURE);
        }
    }
}

static void kct_guition_penalty_aim(kct_guition_penalty_scene *scene, int x, int y, uint64_t now)
{
    kct_guition_penalty_scene_touch(scene, true, (uint16_t)x, (uint16_t)y, now);
    kct_guition_penalty_scene_touch(scene, false, 0u, 0u, now + 1000u);
}

static void kct_guition_penalty_hold(kct_guition_penalty_scene *scene, uint64_t now, uint64_t duration)
{
    kct_guition_penalty_scene_touch(scene, true, 410u, 250u, now);
    kct_unit_test_check(scene->phase == KCT_PENALTY_CHARGING, "begin charging");
    kct_guition_penalty_scene_touch(scene, false, 0u, 0u, now + duration);
    kct_unit_test_check(scene->phase == KCT_PENALTY_FLIGHT, "release launches once");
}

static void kct_guition_penalty_test_touch_power(void)
{
    kct_guition_penalty_scene scene;
    kct_guition_penalty_scene_initialize(&scene, 0u);
    kct_guition_penalty_aim(&scene, 10, 10, 1000u);
    kct_unit_test_check(scene.aim_x == 0 && scene.aim_y == -52, "ignore unrelated touch");
    kct_guition_penalty_scene_touch(&scene, true, 210u, 158u, 3000u);
    kct_unit_test_check(scene.aim_x < 0 && scene.aim_y < 0, "aim left");
    kct_guition_penalty_scene_touch(&scene, true, 270u, 158u, 4000u);
    kct_unit_test_check(scene.aim_x > 0, "drag aim right");
    kct_guition_penalty_scene_touch(&scene, false, 0u, 0u, 5000u);
    kct_guition_penalty_scene_touch(&scene, true, 410u, 250u, 10000u);
    kct_guition_penalty_scene_advance(&scene, 510000u);
    kct_unit_test_check(scene.power == 50u, "power rises to 50 percent");
    kct_guition_penalty_scene_touch(&scene, true, 410u, 250u, 1010000u);
    kct_unit_test_check(scene.power == 100u, "held touch does not restart charge");
    kct_guition_penalty_scene_advance(&scene, 1510000u);
    kct_unit_test_check(scene.power == 50u, "power falls to 50 percent");
    kct_guition_penalty_scene_advance(&scene, 2010000u);
    kct_unit_test_check(scene.power == 0u, "power cycles");
    kct_guition_penalty_scene_touch(&scene, false, 0u, 0u, 2810000u);
    kct_unit_test_check(scene.power == 80u && scene.phase == KCT_PENALTY_FLIGHT, "release samples actual timer");
    kct_unit_test_check(scene.target_x > 240, "right aim determines trajectory");
    kct_guition_penalty_scene_touch(&scene, false, 0u, 0u, 2820000u);
    kct_unit_test_check(scene.attempts[0] == 0u, "attempt not counted until crossing");
}

static void kct_guition_penalty_test_outcomes(void)
{
    kct_guition_penalty_scene scene;
    kct_guition_penalty_scene_initialize(&scene, 0u);
    kct_guition_penalty_hold(&scene, 1000u, 100000u);
    kct_guition_penalty_scene_advance(&scene, 2000000u);
    kct_unit_test_check(scene.outcome == KCT_PENALTY_SHORT, "weak shot short");

    kct_guition_penalty_scene_initialize(&scene, 0u);
    kct_guition_penalty_aim(&scene, 292, 199, 1000u);
    kct_guition_penalty_hold(&scene, 10000u, 1000000u);
    kct_guition_penalty_scene_advance(&scene, 2000000u);
    kct_unit_test_check(scene.outcome == KCT_PENALTY_WIDE && scene.ball_x == 469,
        "horizontal ray misses and stops at edge");

    kct_guition_penalty_scene_initialize(&scene, 0u);
    kct_guition_penalty_hold(&scene, 1000u, 600000u);
    kct_guition_penalty_scene_advance(&scene, 2000000u);
    kct_unit_test_check(scene.outcome == KCT_PENALTY_SAVED, "keeper saves centre shot");

    kct_guition_penalty_scene_initialize(&scene, 0u);
    kct_guition_penalty_aim(&scene, 207, 160, 1000u);
    kct_guition_penalty_hold(&scene, 10000u, 1000000u);
    kct_guition_penalty_scene_advance(&scene, 2000000u);
    kct_unit_test_check(scene.outcome == KCT_PENALTY_GOAL && scene.goals[0] == 1u,
        "well-placed powerful corner shot beats keeper");
}

/// @brief Ten alternating shots; compare dirty rendering at every visible state transition.
static void kct_guition_penalty_test_match(void)
{
    kct_guition_penalty_scene scene;
    uint64_t now = 100000u;
    kct_guition_penalty_scene_initialize(&scene, now);
    kct_guition_penalty_check_render(&scene);
    for(unsigned int shot = 0u; shot < 10u; shot++)
    {
        kct_unit_test_check(scene.player == shot % 2u && scene.phase == KCT_PENALTY_READY, "players alternate");
        kct_guition_penalty_aim(&scene, shot % 2u == 0u ? 207 : 273, 160, now + 1000u);
        kct_guition_penalty_check_render(&scene);
        now += 10000u;
        kct_guition_penalty_scene_touch(&scene, true, 410u, 250u, now);
        for(unsigned int step = 1u; step <= 20u; step++)
        {
            kct_guition_penalty_scene_advance(&scene, now + step * 50000u);
            kct_guition_penalty_check_render(&scene);
        }
        now += 1000000u;
        kct_guition_penalty_scene_touch(&scene, false, 0u, 0u, now);
        kct_guition_penalty_check_render(&scene);
        for(unsigned int step = 1u; step <= 20u; step++)
        {
            kct_guition_penalty_scene_advance(&scene, now + step * 16667u);
            kct_guition_penalty_check_render(&scene);
        }
        now += 20u * 16667u;
        kct_unit_test_check(scene.phase == KCT_PENALTY_RESULT, "result reached");
        kct_unit_test_check(scene.attempts[0] + scene.attempts[1] == shot + 1u, "exactly one attempt recorded");
        // A press during the result must not start the next shot or survive as a new press.
        kct_guition_penalty_scene_touch(&scene, true, 410u, 250u, now + 1000u);
        now += 1300000u;
        kct_guition_penalty_scene_advance(&scene, now);
        kct_guition_penalty_check_render(&scene);
        kct_guition_penalty_scene_touch(&scene, true, 410u, 250u, now + 1000u);
        kct_unit_test_check(scene.phase != KCT_PENALTY_CHARGING, "held touch cannot fire again");
        now += 2000u;
        kct_guition_penalty_scene_touch(&scene, false, 0u, 0u, now);
    }
    kct_unit_test_check(scene.phase == KCT_PENALTY_FINISHED && scene.attempts[0] == 5u && scene.attempts[1] == 5u,
        "five attempts per player");
    for(unsigned int player = 0u; player < 2u; player++)
    {
        unsigned int goals = 0u;
        for(unsigned int shot = 0u; shot < 5u; shot++)
        {
            kct_unit_test_check(scene.shots[player][shot] != KCT_PENALTY_PENDING, "all shots recorded");
            if(scene.shots[player][shot] == KCT_PENALTY_GOAL)
            {
                goals++;
            }
        }
        kct_unit_test_check(goals == scene.goals[player], "score matches recorded outcomes");
    }
    kct_guition_penalty_scene_touch(&scene, true, 410u, 250u, now + 1000u);
    kct_guition_penalty_check_render(&scene);
    kct_unit_test_check(scene.phase == KCT_PENALTY_READY && scene.attempts[0] == 0u && scene.attempts[1] == 0u &&
            scene.goals[0] == 0u && scene.goals[1] == 0u,
        "replay clears match");
}

static void kct_guition_penalty_test_fps_and_bounds(void)
{
    kct_guition_penalty_scene scene;
    kct_guition_penalty_scene_initialize(&scene, 100u);
    for(int frame = 0; frame < 60; frame++)
    {
        kct_guition_penalty_scene_frame_completed(&scene);
    }
    kct_unit_test_check(!kct_guition_penalty_scene_update_fps(&scene, 999999u), "wait full second");
    kct_unit_test_check(kct_guition_penalty_scene_update_fps(&scene, 1000100u) && scene.frames_per_second == 60u,
        "measure FPS");
    kct_unit_test_check(kct_guition_penalty_scene_update_fps(&scene, 0u) && scene.frames_per_second == 0u,
        "clock rollback resets FPS");
    const kct_guition_penalty_rectangle invalid = {-1, 0, 1, 1};
    const kct_guition_penalty_rectangle valid = {0, 0, 32, 16};
    kct_unit_test_check(!kct_guition_penalty_scene_render(&scene, &invalid, tile_pixels, KCT_PENALTY_BUFFER_PIXELS),
        "reject outside screen");
    kct_unit_test_check(!kct_guition_penalty_scene_render(&scene, &valid, tile_pixels, 511u),
        "reject undersized buffer");
}

int main(void)
{
    kct_guition_penalty_test_touch_power();
    kct_guition_penalty_test_outcomes();
    kct_guition_penalty_test_match();
    kct_guition_penalty_test_fps_and_bounds();
    printf("PASS: penalty shootout touch, power, outcomes, ten-shot match, replay, dirty rendering and FPS.\n");
    return EXIT_SUCCESS;
}

// End of file.
