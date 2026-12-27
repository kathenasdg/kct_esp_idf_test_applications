///
/// @file kct_guition_football_scene_test.c
///
/// @brief Verify football movement, collisions, input, FPS and dirty-tile compositing natively.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kct_guition_football_scene.h"

static uint16_t framebuffer[KCT_FOOTBALL_WIDTH * KCT_FOOTBALL_HEIGHT];
static uint16_t reference_pixels[KCT_FOOTBALL_WIDTH * KCT_FOOTBALL_HEIGHT];
static uint16_t tile_pixels[KCT_FOOTBALL_BUFFER_PIXELS];

/// @brief Check a condition in Debug and Release builds without assertion macros.
static void kct_football_test_check(bool condition, const char *description)
{
    if(!condition)
    {
        fprintf(stderr, "FAIL: %s\n", description);
        exit(EXIT_FAILURE);
    }
}

/// @brief Simulate successful transfers and verify the exact incremental image.
static size_t kct_football_test_flush(kct_guition_football_scene *scene)
{
    size_t transferred = 0u;
    kct_guition_football_rectangle rectangle = {0};
    while(kct_guition_football_scene_next_dirty(scene, &rectangle))
    {
        const size_t width = (size_t)(rectangle.x_end - rectangle.x_start);
        const size_t height = (size_t)(rectangle.y_end - rectangle.y_start);
        kct_football_test_check(rectangle.x_start >= 0 && rectangle.y_start >= 0 &&
                rectangle.x_end <= KCT_FOOTBALL_WIDTH && rectangle.y_end <= KCT_FOOTBALL_HEIGHT && width > 0u &&
                height > 0u && width * height <= KCT_FOOTBALL_BUFFER_PIXELS,
            "dirty rectangle is within the screen and transfer buffer");
        kct_football_test_check(kct_guition_football_scene_render(scene, &rectangle, tile_pixels,
                                    KCT_FOOTBALL_BUFFER_PIXELS),
            "render dirty region");
        for(int row = rectangle.y_start; row < rectangle.y_end; row++)
        {
            memcpy(&framebuffer[row * KCT_FOOTBALL_WIDTH + rectangle.x_start],
                &tile_pixels[(size_t)(row - rectangle.y_start) * width], width * sizeof(uint16_t));
        }
        transferred += width * height;
        kct_guition_football_scene_clear_dirty(scene, &rectangle);
    }
    const kct_guition_football_rectangle full_screen = {0, 0, KCT_FOOTBALL_WIDTH, KCT_FOOTBALL_HEIGHT};
    kct_football_test_check(kct_guition_football_scene_render(scene, &full_screen, reference_pixels,
                                sizeof(reference_pixels) / sizeof(reference_pixels[0])),
        "full reference render");
    kct_football_test_check(memcmp(framebuffer, reference_pixels, sizeof(framebuffer)) == 0,
        "incremental image equals full redraw (no stale pixels, including overlap and HUD)");
    return transferred;
}

/// @brief Check complete first paint, idle state, removal and transparent sprite corners.
static void kct_football_test_render(void)
{
    kct_guition_football_scene scene;
    kct_guition_football_scene_initialize(&scene, 0u);
    kct_football_test_check(scene.football_count == 1u, "one football on startup");
    kct_football_test_check(kct_football_test_flush(&scene) == KCT_FOOTBALL_WIDTH * KCT_FOOTBALL_HEIGHT,
        "initial screen painted exactly once");
    kct_football_test_check(kct_football_test_flush(&scene) == 0u, "clean screen produces no transfers");
    const int x = scene.footballs[0].x_position / KCT_FOOTBALL_POSITION_SCALE;
    const int y = scene.footballs[0].y_position / KCT_FOOTBALL_POSITION_SCALE;
    kct_football_test_check(framebuffer[y * KCT_FOOTBALL_WIDTH + x] == 0x1082u, "black football centre");
    kct_football_test_check(framebuffer[(y - 6) * KCT_FOOTBALL_WIDTH + x - 7] == 0xffffu, "white football panel");
    kct_football_test_check(framebuffer[28 * KCT_FOOTBALL_WIDTH + 448] == 0xffffu &&
            framebuffer[28 * KCT_FOOTBALL_WIDTH + 392] == 0xffffu,
        "visible plus and minus glyphs");
    kct_football_test_check(kct_guition_football_scene_advance(&scene, 16667u), "normal movement");
    kct_football_test_check(kct_football_test_flush(&scene) < KCT_FOOTBALL_WIDTH * KCT_FOOTBALL_HEIGHT,
        "one moving football uses less than a full-screen transfer");
    kct_football_test_check(kct_guition_football_scene_remove(&scene), "remove first ball");
    kct_football_test_flush(&scene);
    kct_football_test_check(framebuffer[y * KCT_FOOTBALL_WIDTH + x] != 0x1082u, "removed football leaves no trail");
    const kct_guition_football_rectangle invalid = {-1, 0, 1, 1};
    const kct_guition_football_rectangle valid = {0, 0, 32, 16};
    kct_football_test_check(!kct_guition_football_scene_render(&scene, &invalid, tile_pixels,
                                KCT_FOOTBALL_BUFFER_PIXELS),
        "reject out-of-bounds rectangle");
    kct_football_test_check(!kct_guition_football_scene_render(&scene, &valid, tile_pixels, 511u),
        "reject undersized pixel buffer");
}

/// @brief Verify all sprite pixels fit an exact 32 x 32 half-open box at the last screen row/column.
static void kct_football_test_sprite_size(void)
{
    kct_guition_football_scene scene;
    kct_guition_football_scene_initialize(&scene, 0u);
    const int x = KCT_FOOTBALL_WIDTH - KCT_FOOTBALL_RADIUS;
    const int y = KCT_FOOTBALL_HEIGHT - KCT_FOOTBALL_RADIUS;
    scene.footballs[0].x_position = x * KCT_FOOTBALL_POSITION_SCALE;
    scene.footballs[0].y_position = y * KCT_FOOTBALL_POSITION_SCALE;

    const kct_guition_football_rectangle screen = {0, 0, KCT_FOOTBALL_WIDTH, KCT_FOOTBALL_HEIGHT};
    kct_football_test_check(kct_guition_football_scene_render(&scene, &screen, framebuffer,
                                KCT_FOOTBALL_WIDTH * KCT_FOOTBALL_HEIGHT),
        "render at bottom-right contact");
    scene.football_count = 0u;
    kct_football_test_check(kct_guition_football_scene_render(&scene, &screen, reference_pixels,
                                KCT_FOOTBALL_WIDTH * KCT_FOOTBALL_HEIGHT),
        "render empty comparison");
    // Removing the ball changes the HUD count and minus button above row 48.
    for(int row = 48; row < KCT_FOOTBALL_HEIGHT; row++)
    {
        for(int column = 0; column < KCT_FOOTBALL_WIDTH; column++)
        {
            if(row < KCT_FOOTBALL_HEIGHT - KCT_FOOTBALL_DIAMETER || column < KCT_FOOTBALL_WIDTH - KCT_FOOTBALL_DIAMETER)
            {
                const int index = row * KCT_FOOTBALL_WIDTH + column;
                kct_football_test_check(framebuffer[index] == reference_pixels[index],
                    "no sprite pixels outside exact 32 x 32 rectangle");
            }
        }
    }
    kct_football_test_check(framebuffer[y * KCT_FOOTBALL_WIDTH + KCT_FOOTBALL_WIDTH - 1] == 0x1082u &&
            framebuffer[(KCT_FOOTBALL_HEIGHT - 1) * KCT_FOOTBALL_WIDTH + x] == 0x1082u,
        "sprite reaches the final screen row and column");
    const int corner = (KCT_FOOTBALL_HEIGHT - 1) * KCT_FOOTBALL_WIDTH + KCT_FOOTBALL_WIDTH - 1;
    kct_football_test_check(framebuffer[corner] == reference_pixels[corner], "new sprite corners remain transparent");
}

/// @brief Compute twice the total unit-mass kinetic energy in integer velocity units.
static int64_t kct_football_test_energy(const kct_guition_football_scene *scene)
{
    int64_t energy = 0;
    for(size_t index = 0u; index < scene->football_count; index++)
    {
        const int64_t x_velocity = scene->footballs[index].x_velocity;
        const int64_t y_velocity = scene->footballs[index].y_velocity;
        energy += x_velocity * x_velocity + y_velocity * y_velocity;
    }
    return energy;
}

/// @brief Check exact wall contact, overshoot and elapsed-time scaling in both axes.
static void kct_football_test_boundaries(void)
{
    kct_guition_football_scene scene;
    kct_guition_football_scene_initialize(&scene, 0u);
    kct_football_test_check(KCT_FOOTBALL_DIAMETER == 32 && KCT_FOOTBALL_RADIUS == 16,
        "32 x 32 sprite with a 16-pixel collision radius");
    const int32_t minimum = KCT_FOOTBALL_RADIUS * KCT_FOOTBALL_POSITION_SCALE;
    const int32_t maximum_x = (KCT_FOOTBALL_WIDTH - KCT_FOOTBALL_RADIUS) * KCT_FOOTBALL_POSITION_SCALE;
    const int32_t maximum_y = (KCT_FOOTBALL_HEIGHT - KCT_FOOTBALL_RADIUS) * KCT_FOOTBALL_POSITION_SCALE;
    kct_guition_football *ball = &scene.footballs[0];
    *ball = (kct_guition_football){minimum + 1000000, minimum + 1000000, -100, -100};
    kct_guition_football_scene_advance(&scene, 10000u);
    kct_football_test_check(ball->x_position == minimum && ball->y_position == minimum && ball->x_velocity == 100 &&
            ball->y_velocity == 100,
        "exact top-left corner bounce");
    *ball = (kct_guition_football){maximum_x - 1000000, maximum_y - 1000000, 100, 100};
    kct_guition_football_scene_advance(&scene, 10000u);
    kct_football_test_check(ball->x_position == maximum_x && ball->y_position == maximum_y &&
            ball->x_velocity == -100 && ball->y_velocity == -100,
        "exact bottom-right 32-pixel sprite contact");
    *ball = (kct_guition_football){maximum_x - 1000000, maximum_y - 1000000, 100, 100};
    kct_guition_football_scene_advance(&scene, 30000u);
    kct_football_test_check(ball->x_position == maximum_x - 2000000 && ball->y_position == maximum_y - 2000000 &&
            ball->x_velocity == -100 && ball->y_velocity == -100,
        "bottom-right overshoot reflected");
    *ball = (kct_guition_football){minimum + 1000000, minimum + 1000000, -100, -100};
    kct_guition_football_scene_advance(&scene, 30000u);
    kct_football_test_check(ball->x_position == minimum + 2000000 && ball->y_position == minimum + 2000000 &&
            ball->x_velocity == 100 && ball->y_velocity == 100,
        "top-left overshoot reflected");
    *ball = (kct_guition_football){100000000, 100000000, 100, 100};
    kct_guition_football_scene_advance(&scene, 1000000u);
    kct_football_test_check(ball->x_position == 110000000 && ball->y_position == 110000000,
        "long stalls capped to 100 milliseconds");
    kct_guition_football_scene_initialize(&scene, 0u);

    while(kct_guition_football_scene_add(&scene))
    {
        // Populate all available slots.
    }
    kct_football_test_check(scene.football_count == KCT_FOOTBALL_MAX_COUNT, "stress test has all 32 footballs");
    const int64_t initial_energy = kct_football_test_energy(&scene);
    const int64_t minimum_distance = (KCT_FOOTBALL_DIAMETER - 1LL) * KCT_FOOTBALL_POSITION_SCALE;
    for(size_t step = 0u; step < 20000u; step++)
    {
        kct_guition_football_scene_advance(&scene, 1000u + (step * 7919u) % 110000u);
        for(size_t index = 0u; index < scene.football_count; index++)
        {
            ball = &scene.footballs[index];
            kct_football_test_check(ball->x_position >= minimum && ball->x_position <= maximum_x &&
                    ball->y_position >= minimum && ball->y_position <= maximum_y,
                "all sprite edges remain inside screen");
            for(size_t other = index + 1u; other < scene.football_count; other++)
            {
                const int64_t x_distance = (int64_t)scene.footballs[other].x_position - ball->x_position;
                const int64_t y_distance = (int64_t)scene.footballs[other].y_position - ball->y_position;
                kct_football_test_check(x_distance * x_distance + y_distance * y_distance >=
                        minimum_distance * minimum_distance,
                    "crowded scene penetration below one pixel");
            }
        }
    }
    // Rounded integer impulses are not exactly energy conserving for arbitrary contact angles.
    const int64_t final_energy = kct_football_test_energy(&scene);
    kct_football_test_check(final_energy * 100 >= initial_energy * 85 && final_energy * 100 <= initial_energy * 115,
        "bounded kinetic energy drift during stress run");
}

/// @brief Return the squared distance between two fixed-point centres.
static int64_t kct_football_test_distance_squared(const kct_guition_football *first, const kct_guition_football *second)
{
    const int64_t x_distance = (int64_t)second->x_position - first->x_position;
    const int64_t y_distance = (int64_t)second->y_position - first->y_position;

    return x_distance * x_distance + y_distance * y_distance;
}

/// @brief Configure an isolated pair for deterministic collision scenarios.
static void kct_football_test_pair(kct_guition_football_scene *scene, kct_guition_football first,
    kct_guition_football second)
{
    kct_guition_football_scene_initialize(scene, 0u);
    scene->football_count = 2u;
    scene->footballs[0] = first;
    scene->footballs[1] = second;
}

/// @brief Verify head-on exchange, glancing impulses and non-approaching contacts.
static void kct_football_test_collisions(void)
{
    kct_guition_football_scene scene;
    const int64_t diameter = (int64_t)KCT_FOOTBALL_DIAMETER * KCT_FOOTBALL_POSITION_SCALE;
    kct_guition_football *first = &scene.footballs[0];
    kct_guition_football *second = &scene.footballs[1];

    kct_football_test_pair(&scene, (kct_guition_football){100000000, 100000000, 150, 0},
        (kct_guition_football){132000000, 100000000, -50, 0});
    kct_guition_football_scene_advance(&scene, 1000u);
    kct_football_test_check(first->x_velocity == -50 && second->x_velocity == 150 && first->y_velocity == 0 &&
            second->y_velocity == 0,
        "head-on equal-mass velocity exchange");
    kct_football_test_check(kct_football_test_distance_squared(first, second) >= diameter * diameter,
        "head-on penetration resolved");
    kct_guition_football_scene_advance(&scene, 10000u);
    kct_football_test_check(first->x_velocity == -50 && second->x_velocity == 150,
        "separating balls do not bounce again");

    // A 3:4:5 contact normal: the normal impulse is (36, 48) px/s.
    kct_football_test_pair(&scene, (kct_guition_football){100000000, 100000000, 100, 0},
        (kct_guition_football){119200000, 125600000, 0, 0});
    kct_guition_football_scene_advance(&scene, 1u);
    kct_football_test_check(first->x_velocity == 64 && first->y_velocity == -48 && second->x_velocity == 36 &&
            second->y_velocity == 48,
        "glancing collision preserves tangential motion");
    kct_football_test_check(first->x_velocity + second->x_velocity == 100 &&
            first->y_velocity + second->y_velocity == 0,
        "linear momentum conserved");
    kct_football_test_check(first->x_velocity * first->x_velocity + first->y_velocity * first->y_velocity +
                second->x_velocity * second->x_velocity + second->y_velocity * second->y_velocity ==
            10000,
        "kinetic energy conserved for exact integer impulse");

    kct_football_test_pair(&scene, (kct_guition_football){100000000, 100000000, -100, 0},
        (kct_guition_football){120000000, 100000000, 100, 0});
    kct_guition_football_scene_advance(&scene, 1000u);
    kct_football_test_check(first->x_velocity == -100 && second->x_velocity == 100 &&
            kct_football_test_distance_squared(first, second) >= diameter * diameter,
        "overlap correction without an impulse for separating contacts");

    kct_football_test_pair(&scene, (kct_guition_football){100000000, 100000000, 0, 0},
        (kct_guition_football){100000000, 100000000, 0, 0});
    kct_football_test_flush(&scene);
    kct_football_test_check(kct_guition_football_scene_advance(&scene, 1000u),
        "coincident stationary balls separate without division by zero");
    kct_football_test_check(kct_football_test_distance_squared(first, second) >= diameter * diameter &&
            first->x_velocity == 0 && second->x_velocity == 0,
        "coincident centres acquire no spurious velocity");
    kct_football_test_flush(&scene);

    kct_football_test_pair(&scene, (kct_guition_football){100000000, 100000000, 200, 0},
        (kct_guition_football){140000000, 133000000, -200, 0});
    kct_guition_football_scene_advance(&scene, 100000u);
    kct_football_test_check(first->x_velocity == 200 && second->x_velocity == -200,
        "near miss outside circular footprint does not collide");
}

/// @brief Exercise fast crossings, wall contacts and momentum transfer through a chain.
static void kct_football_test_collision_stress(void)
{
    kct_guition_football_scene scene;
    kct_guition_football *first = &scene.footballs[0];
    kct_guition_football *second = &scene.footballs[1];
    const int32_t minimum = KCT_FOOTBALL_RADIUS * KCT_FOOTBALL_POSITION_SCALE;
    const int64_t diameter = (int64_t)KCT_FOOTBALL_DIAMETER * KCT_FOOTBALL_POSITION_SCALE;

    kct_football_test_pair(&scene, (kct_guition_football){100000000, 100000000, 2000, 0},
        (kct_guition_football){300000000, 100000000, -2000, 0});
    kct_guition_football_scene_advance(&scene, 100000u);
    kct_football_test_check(first->x_velocity == -2000 && second->x_velocity == 2000 &&
            first->x_position < second->x_position,
        "adaptive substeps prevent a fast head-on crossing");

    kct_football_test_pair(&scene, (kct_guition_football){minimum, 100000000, 0, 0},
        (kct_guition_football){minimum + (int32_t)diameter, 100000000, -200, 0});
    kct_guition_football_scene_advance(&scene, 100000u);
    kct_football_test_check(first->x_position >= minimum && second->x_position >= minimum &&
            kct_football_test_distance_squared(first, second) >= diameter * diameter && second->x_velocity == 200,
        "ball pressed against wall rebounds without leaving screen");

    kct_football_test_pair(&scene, (kct_guition_football){100000000, 100000000, 200, 0},
        (kct_guition_football){132000000, 100000000, 0, 0});
    scene.football_count = 3u;
    scene.footballs[2] = (kct_guition_football){164000000, 100000000, 0, 0};
    kct_guition_football_scene_advance(&scene, 100000u);
    kct_football_test_check(first->x_velocity == 0 && second->x_velocity == 0 && scene.footballs[2].x_velocity == 200,
        "three-ball chain transfers the normal impulse");
}

/// @brief Confirm that spawning never introduces overlapping centres, including a blocked preferred spawn.
static void kct_football_test_spawn(void)
{
    kct_guition_football_scene scene;
    kct_guition_football_scene_initialize(&scene, 0u);
    scene.spawn_sequence = 0u;
    const int64_t diameter = (int64_t)KCT_FOOTBALL_DIAMETER * KCT_FOOTBALL_POSITION_SCALE;
    for(size_t index = 1u; index < KCT_FOOTBALL_MAX_COUNT; index++)
    {
        kct_football_test_check(kct_guition_football_scene_add(&scene), "spawn into available space");
        for(size_t previous = 0u; previous < index; previous++)
        {
            kct_football_test_check(kct_football_test_distance_squared(&scene.footballs[previous],
                                        &scene.footballs[index]) >= diameter * diameter,
                "new ball has clear circular footprint");
        }
    }
    kct_football_test_check(!kct_guition_football_scene_add(&scene), "maximum count still enforced");
}

/// @brief Check button hit testing, release gating, overlap and capacity limits.
static void kct_football_test_touch_and_overlap(void)
{
    kct_guition_football_scene scene;
    kct_guition_football_scene_initialize(&scene, 0u);
    kct_football_test_flush(&scene);
    kct_guition_football_scene_touch(&scene, true, 448u, 28u);
    kct_football_test_check(scene.football_count == 2u, "plus button adds one football");
    kct_guition_football_scene_touch(&scene, true, 448u, 28u);
    kct_guition_football_scene_touch(&scene, true, 392u, 28u);
    kct_football_test_check(scene.football_count == 2u, "hold and drag do not autorepeat");
    kct_guition_football_scene_touch(&scene, false, 0u, 0u);
    kct_guition_football_scene_touch(&scene, true, 472u, 28u);
    kct_football_test_check(scene.football_count == 2u, "exclusive right button edge");
    kct_guition_football_scene_touch(&scene, false, 0u, 0u);
    kct_guition_football_scene_touch(&scene, true, 392u, 28u);
    kct_football_test_check(scene.football_count == 1u, "minus button removes one football");

    for(size_t index = 1u; index < KCT_FOOTBALL_MAX_COUNT; index++)
    {
        kct_football_test_check(kct_guition_football_scene_add(&scene), "add until maximum");
    }

    kct_football_test_check(!kct_guition_football_scene_add(&scene), "maximum count enforced");
    kct_football_test_flush(&scene);

    for(size_t frame = 0u; frame < 120u; frame++)
    {
        kct_guition_football_scene_advance(&scene, 16667u);
        kct_football_test_flush(&scene);
    }

    while(scene.football_count != 0u)
    {
        kct_football_test_check(kct_guition_football_scene_remove(&scene), "remove until empty");
        kct_football_test_flush(&scene);
    }

    kct_football_test_check(!kct_guition_football_scene_remove(&scene), "minimum count enforced");
    kct_football_test_check(!kct_guition_football_scene_advance(&scene, 16667u), "zero balls is idle");
}

/// @brief Verify actual measured frame rate, long samples and timer rollback.
static void kct_football_test_fps(void)
{
    kct_guition_football_scene scene;
    kct_guition_football_scene_initialize(&scene, 500u);

    for(size_t frame = 0u; frame < 60u; frame++)
    {
        kct_guition_football_scene_frame_completed(&scene);
    }

    kct_football_test_check(!kct_guition_football_scene_update_fps(&scene, 1000499u),
        "do not publish before one second");
    kct_football_test_check(kct_guition_football_scene_update_fps(&scene, 1000500u) && scene.frames_per_second == 60u,
        "60 completed frames in one second");

    for(size_t frame = 0u; frame < 45u; frame++)
    {
        kct_guition_football_scene_frame_completed(&scene);
    }

    kct_football_test_check(kct_guition_football_scene_update_fps(&scene, 2500500u) && scene.frames_per_second == 30u,
        "45 frames in 1.5 seconds");
    kct_football_test_check(kct_guition_football_scene_update_fps(&scene, 3500500u) && scene.frames_per_second == 0u,
        "zero completed frames reports zero FPS");
    kct_football_test_check(kct_guition_football_scene_update_fps(&scene, 1u) && scene.frames_completed == 0u &&
            scene.frames_per_second == 0u,
        "clock rollback resets counters");
}

int main(void)
{
    kct_football_test_render();
    kct_football_test_sprite_size();
    kct_football_test_boundaries();
    kct_football_test_collisions();
    kct_football_test_collision_stress();
    kct_football_test_spawn();
    kct_football_test_touch_and_overlap();
    kct_football_test_fps();
    printf("PASS: football movement, collisions, controls, FPS and incremental rendering\n");

    return EXIT_SUCCESS;
}

// End of file.
