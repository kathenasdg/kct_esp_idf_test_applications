///
/// @file kct_guition_football_scene_test.c
///
/// @brief Native tests for the retained football physics.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <stdio.h>
#include <stdlib.h>

#include "kct_guition_football_scene.h"

/// @brief Check a condition in Debug and Release builds without assertion macros.
static void kct_football_test_check(bool condition, const char *description)
{
    if(!condition)
    {
        fprintf(stderr, "FAIL: %s\n", description);
        exit(EXIT_FAILURE);
    }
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
    kct_guition_football_scene_initialize(&scene);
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
    kct_guition_football_scene_initialize(&scene);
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
    kct_guition_football_scene_initialize(scene);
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
    kct_football_test_check(kct_guition_football_scene_advance(&scene, 1000u),
        "coincident stationary balls separate without division by zero");
    kct_football_test_check(kct_football_test_distance_squared(first, second) >= diameter * diameter &&
            first->x_velocity == 0 && second->x_velocity == 0,
        "coincident centres acquire no spurious velocity");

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
    kct_guition_football_scene_initialize(&scene);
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

/// @brief Check count bounds, movement and the empty state.
static void kct_football_test_counts(void)
{
    kct_guition_football_scene scene;
    kct_guition_football_scene_initialize(&scene);
    kct_football_test_check(scene.football_count == 1u, "one ball at startup");
    kct_football_test_check(!kct_guition_football_scene_advance(&scene, 0u), "zero elapsed time");
    kct_football_test_check(kct_guition_football_scene_advance(&scene, 16667u), "normal movement");
    while(scene.football_count < KCT_FOOTBALL_MAX_COUNT)
    {
        kct_football_test_check(kct_guition_football_scene_add(&scene), "add to capacity");
    }
    kct_football_test_check(!kct_guition_football_scene_add(&scene), "maximum count enforced");
    while(scene.football_count > 0u)
    {
        kct_football_test_check(kct_guition_football_scene_remove(&scene), "remove newest ball");
    }
    kct_football_test_check(!kct_guition_football_scene_remove(&scene), "minimum count enforced");
    kct_football_test_check(!kct_guition_football_scene_advance(&scene, 16667u), "empty scene stays idle");
    kct_football_test_check(kct_guition_football_scene_add(&scene), "restart from empty");
}

int main(void)
{
    kct_football_test_boundaries();
    kct_football_test_collisions();
    kct_football_test_collision_stress();
    kct_football_test_spawn();
    kct_football_test_counts();
    puts("PASS: football physics, collisions, spawning and count limits");
    return EXIT_SUCCESS;
}

// End of file.
