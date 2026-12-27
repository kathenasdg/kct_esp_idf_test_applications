///
/// @file kct_guition_football_scene.c
///
/// @brief Original football physics, independent of LVGL and hardware.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <math.h>
#include <string.h>

#include "kct_guition_football_scene.h"

/// @brief Check for an occupied spawn location using the circular sprite footprint.
static bool kct_guition_football_spawn_available(const kct_guition_football_scene *scene, int32_t x_position,
    int32_t y_position)
{
    const int64_t diameter = (int64_t)KCT_FOOTBALL_DIAMETER * KCT_FOOTBALL_POSITION_SCALE;
    for(size_t index = 0u; index < scene->football_count; index++)
    {
        const int64_t x_distance = (int64_t)scene->footballs[index].x_position - x_position;
        const int64_t y_distance = (int64_t)scene->footballs[index].y_position - y_position;
        if(x_distance * x_distance + y_distance * y_distance < diameter * diameter)
        {
            return false;
        }
    }
    return true;
}

/// @brief Find an unoccupied position, retaining the preferred deterministic spawn if possible.
static bool kct_guition_football_find_spawn(const kct_guition_football_scene *scene, kct_guition_football *football)
{
    if(kct_guition_football_spawn_available(scene, football->x_position, football->y_position))
    {
        return true;
    }

    // A finer fallback grid avoids introducing an overlapping ball into a crowded scene.
    const int grid_spacing_pixels = 8;
    for(int y = KCT_FOOTBALL_RADIUS; y <= KCT_FOOTBALL_HEIGHT - KCT_FOOTBALL_RADIUS; y += grid_spacing_pixels)
    {
        for(int x = KCT_FOOTBALL_RADIUS; x <= KCT_FOOTBALL_WIDTH - KCT_FOOTBALL_RADIUS; x += grid_spacing_pixels)
        {
            const int32_t x_position = x * KCT_FOOTBALL_POSITION_SCALE;
            const int32_t y_position = y * KCT_FOOTBALL_POSITION_SCALE;
            if(kct_guition_football_spawn_available(scene, x_position, y_position))
            {
                football->x_position = x_position;
                football->y_position = y_position;
                return true;
            }
        }
    }
    return false;
}

/// @brief Spawn a ball with deterministic, varied positions and velocities.
bool kct_guition_football_scene_add(kct_guition_football_scene *scene)
{
    if(scene->football_count >= KCT_FOOTBALL_MAX_COUNT)
    {
        return false;
    }

    const uint32_t sequence = scene->spawn_sequence;
    kct_guition_football candidate = {0};
    kct_guition_football *football = &candidate;
    football->x_position =
        (int32_t)(KCT_FOOTBALL_RADIUS + (224u + sequence * 73u) % (KCT_FOOTBALL_WIDTH - KCT_FOOTBALL_DIAMETER)) *
        KCT_FOOTBALL_POSITION_SCALE;
    football->y_position =
        (int32_t)(KCT_FOOTBALL_RADIUS + (120u + sequence * 43u) % (KCT_FOOTBALL_HEIGHT - KCT_FOOTBALL_DIAMETER)) *
        KCT_FOOTBALL_POSITION_SCALE;
    football->x_velocity = (int32_t)(110u + (sequence % 7u) * 17u);
    football->y_velocity = (int32_t)(95u + (sequence % 5u) * 19u);
    if((sequence & 1u) != 0u)
    {
        football->x_velocity = -football->x_velocity;
    }
    if((sequence & 2u) != 0u)
    {
        football->y_velocity = -football->y_velocity;
    }

    if(!kct_guition_football_find_spawn(scene, football))
    {
        return false;
    }
    scene->footballs[scene->football_count++] = candidate;
    scene->spawn_sequence++;
    return true;
}

/// @brief Remove the newest ball.
bool kct_guition_football_scene_remove(kct_guition_football_scene *scene)
{
    if(scene->football_count == 0u)
    {
        return false;
    }

    scene->football_count--;
    return true;
}

/// @brief Begin with one football.
void kct_guition_football_scene_initialize(kct_guition_football_scene *scene)
{
    memset(scene, 0, sizeof(*scene));
    kct_guition_football_scene_add(scene);
}

/// @brief Reflect overshoot at the wall; reverse velocity even at an exact boundary.
static void kct_guition_football_advance_axis(int32_t *position, int32_t *velocity, int extent,
    uint64_t elapsed_microseconds)
{
    const int32_t minimum = KCT_FOOTBALL_RADIUS * KCT_FOOTBALL_POSITION_SCALE;
    const int32_t maximum = (extent - KCT_FOOTBALL_RADIUS) * KCT_FOOTBALL_POSITION_SCALE;
    int64_t next = (int64_t)*position + (int64_t)*velocity * (int64_t)elapsed_microseconds;
    while(next < minimum || next > maximum)
    {
        if(next < minimum)
        {
            next = 2LL * minimum - next;
            *velocity = -*velocity;
        }
        else
        {
            next = 2LL * maximum - next;
            *velocity = -*velocity;
        }
    }
    if((next == minimum && *velocity < 0) || (next == maximum && *velocity > 0))
    {
        *velocity = -*velocity;
    }
    *position = (int32_t)next;
}

/// @brief Clamp a separation correction to the physical screen and reflect outward velocity.
static void kct_guition_football_constrain_axis(int32_t *position, int32_t *velocity, int extent)
{
    const int32_t minimum = KCT_FOOTBALL_RADIUS * KCT_FOOTBALL_POSITION_SCALE;
    const int32_t maximum = (extent - KCT_FOOTBALL_RADIUS) * KCT_FOOTBALL_POSITION_SCALE;
    if(*position <= minimum)
    {
        *position = minimum;
        if(*velocity < 0)
        {
            *velocity = -*velocity;
        }
    }
    else if(*position >= maximum)
    {
        *position = maximum;
        if(*velocity > 0)
        {
            *velocity = -*velocity;
        }
    }
}

/// @brief Resolve one equal-mass circular contact using an elastic normal impulse.
static bool kct_guition_football_collide(kct_guition_football *first, kct_guition_football *second)
{
    const int32_t diameter = KCT_FOOTBALL_DIAMETER * KCT_FOOTBALL_POSITION_SCALE;
    const int32_t x_distance = second->x_position - first->x_position;
    const int32_t y_distance = second->y_position - first->y_position;

    // Reject most pairs before doing floating-point calculations.
    if(x_distance < -diameter || x_distance > diameter || y_distance < -diameter || y_distance > diameter)
    {
        return false;
    }
    const float x_pixels = (float)x_distance / KCT_FOOTBALL_POSITION_SCALE;
    const float y_pixels = (float)y_distance / KCT_FOOTBALL_POSITION_SCALE;
    const float squared_distance = x_pixels * x_pixels + y_pixels * y_pixels;
    const float contact_distance = (float)KCT_FOOTBALL_DIAMETER;
    if(squared_distance > contact_distance * contact_distance)
    {
        return false;
    }

    const float relative_x = (float)first->x_velocity - (float)second->x_velocity;
    const float relative_y = (float)first->y_velocity - (float)second->y_velocity;
    const float distance = sqrtf(squared_distance);
    float normal_x = 1.0f;
    float normal_y = 0.0f;
    if(distance > 0.0f)
    {
        normal_x = x_pixels / distance;
        normal_y = y_pixels / distance;
    }
    else
    {
        // Coincident centres have no geometric normal. Prefer the relative motion.
        const float relative_speed = sqrtf(relative_x * relative_x + relative_y * relative_y);
        if(relative_speed > 0.0f)
        {
            normal_x = relative_x / relative_speed;
            normal_y = relative_y / relative_speed;
        }
    }

    // Only approaching balls exchange their normal velocity components.
    // Round the shared impulse once so the integer velocity representation preserves momentum.
    const float approach_speed = relative_x * normal_x + relative_y * normal_y;
    bool changed = false;
    if(approach_speed > 0.0f)
    {
        const int32_t impulse_x = (int32_t)lroundf(approach_speed * normal_x);
        const int32_t impulse_y = (int32_t)lroundf(approach_speed * normal_y);
        first->x_velocity -= impulse_x;
        first->y_velocity -= impulse_y;
        second->x_velocity += impulse_x;
        second->y_velocity += impulse_y;
        changed = impulse_x != 0 || impulse_y != 0;
    }

    // Separate penetrations even if the velocities are already moving apart.
    // A tiny slop avoids repeatedly solving the same rounded contact.
    if(distance < contact_distance)
    {
        const float correction = (contact_distance - distance + 0.002f) * 0.5f * KCT_FOOTBALL_POSITION_SCALE;
        const int32_t correction_x = (int32_t)lroundf(normal_x * correction);
        const int32_t correction_y = (int32_t)lroundf(normal_y * correction);
        first->x_position -= correction_x;
        first->y_position -= correction_y;
        second->x_position += correction_x;
        second->y_position += correction_y;
        kct_guition_football_constrain_axis(&first->x_position, &first->x_velocity, KCT_FOOTBALL_WIDTH);
        kct_guition_football_constrain_axis(&first->y_position, &first->y_velocity, KCT_FOOTBALL_HEIGHT);
        kct_guition_football_constrain_axis(&second->x_position, &second->x_velocity, KCT_FOOTBALL_WIDTH);
        kct_guition_football_constrain_axis(&second->y_position, &second->y_velocity, KCT_FOOTBALL_HEIGHT);
        changed = true;
    }
    return changed;
}

/// @brief Bound each physics step to reduce tunnelling as balls gain speed through collisions.
static uint64_t kct_guition_football_physics_step(const kct_guition_football_scene *scene,
    uint64_t remaining_microseconds)
{
    const uint64_t maximum_step_microseconds = 4000u;
    const uint64_t maximum_travel = 4u * KCT_FOOTBALL_POSITION_SCALE;
    uint64_t step =
        remaining_microseconds < maximum_step_microseconds ? remaining_microseconds : maximum_step_microseconds;
    for(size_t index = 0u; index < scene->football_count; index++)
    {
        const kct_guition_football *football = &scene->footballs[index];
        const int64_t x_velocity = football->x_velocity;
        const int64_t y_velocity = football->y_velocity;
        const uint64_t speed = (uint64_t)(x_velocity < 0 ? -x_velocity : x_velocity) +
            (uint64_t)(y_velocity < 0 ? -y_velocity : y_velocity);
        if(speed != 0u && speed * step > maximum_travel)
        {
            step = maximum_travel / speed;
            if(step == 0u)
            {
                step = 1u;
            }
        }
    }
    return step;
}

/// @brief Move using elapsed time and resolve ball contacts. Return true if a sprite moves.
bool kct_guition_football_scene_advance(kct_guition_football_scene *scene, uint64_t elapsed_microseconds)
{
    const uint64_t maximum_step_microseconds = 100000u;
    const unsigned int maximum_collision_passes = 4u;
    if(elapsed_microseconds > maximum_step_microseconds)
    {
        elapsed_microseconds = maximum_step_microseconds;
    }
    if(elapsed_microseconds == 0u || scene->football_count == 0u)
    {
        return false;
    }

    int16_t previous_x[KCT_FOOTBALL_MAX_COUNT], previous_y[KCT_FOOTBALL_MAX_COUNT];
    for(size_t index = 0u; index < scene->football_count; index++)
    {
        previous_x[index] = scene->footballs[index].x_position / KCT_FOOTBALL_POSITION_SCALE;
        previous_y[index] = scene->footballs[index].y_position / KCT_FOOTBALL_POSITION_SCALE;
    }

    while(elapsed_microseconds != 0u)
    {
        const uint64_t step = kct_guition_football_physics_step(scene, elapsed_microseconds);
        for(size_t index = 0u; index < scene->football_count; index++)
        {
            kct_guition_football *football = &scene->footballs[index];
            kct_guition_football_advance_axis(&football->x_position, &football->x_velocity, KCT_FOOTBALL_WIDTH, step);
            kct_guition_football_advance_axis(&football->y_position, &football->y_velocity, KCT_FOOTBALL_HEIGHT, step);
        }
        // Additional passes resolve contacts introduced by neighbouring balls or walls.
        for(unsigned int pass = 0u; pass < maximum_collision_passes; pass++)
        {
            bool contacts_changed = false;
            for(size_t first = 0u; first < scene->football_count; first++)
            {
                for(size_t second = first + 1u; second < scene->football_count; second++)
                {
                    if(kct_guition_football_collide(&scene->footballs[first], &scene->footballs[second]))
                    {
                        contacts_changed = true;
                    }
                }
            }
            if(!contacts_changed)
            {
                break;
            }
        }
        elapsed_microseconds -= step;
    }

    bool changed = false;
    for(size_t index = 0u; index < scene->football_count; index++)
    {
        if(previous_x[index] != scene->footballs[index].x_position / KCT_FOOTBALL_POSITION_SCALE ||
            previous_y[index] != scene->footballs[index].y_position / KCT_FOOTBALL_POSITION_SCALE)
        {
            changed = true;
        }
    }
    return changed;
}

// End of file.
