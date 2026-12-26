///
/// @file kct_guition_witch_scene.c
///
/// @brief Hardware-independent witch pumpkin blast gameplay.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <string.h>

#include "kct_guition_witch_scene.h"

static const kct_guition_witch_rectangle cast_rectangle = {354, 234, 476, 268};
static const uint64_t result_duration_microseconds = 1200000u;
static const uint64_t charge_rise_microseconds = 1000000u;
static const uint64_t target_motion_half_period_microseconds = 800000u;
static const int target_motion_amplitude_pixels = 12;

static void kct_guition_witch_update_target_positions(kct_guition_witch_scene *scene,
    uint64_t now);

/// @brief Prepare a new spell while preserving blasted pumpkins and score.
static void kct_guition_witch_prepare(kct_guition_witch_scene *scene, uint64_t now)
{
    scene->bolt_x = KCT_WITCH_BOLT_X;
    scene->bolt_y = KCT_WITCH_BOLT_Y;
    scene->phase = KCT_WITCH_READY;
    scene->outcome = KCT_WITCH_PENDING;
    scene->power = 0u;
    scene->aim_x = -12;
    scene->aim_y = -50;
    scene->phase_microseconds = now;
    scene->aim_drag = false;
    scene->hit_target = -1;
    scene->hit_target_x = 0;
    kct_guition_witch_update_target_positions(scene, now);
}

void kct_guition_witch_scene_initialize(kct_guition_witch_scene *scene, uint64_t now)
{
    memset(scene, 0, sizeof(*scene));
    scene->now_microseconds = now;
    kct_guition_witch_prepare(scene, now);
}

/// @brief Aim a ray from the fixed spell origin towards a valid point above it.
/// @details The renderer draws the wand along the first third of this direction.
static bool kct_guition_witch_set_aim(kct_guition_witch_scene *scene, int x, int y)
{
    const int dx = x - KCT_WITCH_BOLT_X;
    const int dy = y - KCT_WITCH_BOLT_Y;
    const int distance_squared = dx * dx + dy * dy;
    if(dy >= -8 || distance_squared < 14 * 14 || distance_squared > 180 * 180)
    {
        return false;
    }

    int32_t distance = 1;
    while(distance * distance < distance_squared)
    {
        distance++;
    }

    // Preserve direction and normalise the marker to the visible semicircle.
    const int aim_x = dx * KCT_WITCH_AIM_RADIUS / distance;
    const int aim_y = dy * KCT_WITCH_AIM_RADIUS / distance;
    if(aim_x != scene->aim_x || aim_y != scene->aim_y)
    {
        scene->aim_x = aim_x;
        scene->aim_y = aim_y;
    }

    return true;
}

/// @brief A triangular 0-100-0 power meter, one second in each direction.
static unsigned int kct_guition_witch_power(uint64_t elapsed)
{
    const uint64_t cycle = elapsed % (2u * charge_rise_microseconds);
    const uint64_t rise = cycle <= charge_rise_microseconds ? cycle :
        2u * charge_rise_microseconds - cycle;
    return (unsigned int)(rise * 100u / charge_rise_microseconds);
}

/// @brief Oscillating horizontal offset for one pumpkin target.
static int kct_guition_witch_target_offset(uint64_t now, unsigned int index)
{
    const uint64_t phase = (now + (uint64_t)index * 170000u) %
        (2u * target_motion_half_period_microseconds);
    if(phase < target_motion_half_period_microseconds)
    {
        return -target_motion_amplitude_pixels + (int)(phase *
            (uint64_t)(2 * target_motion_amplitude_pixels) /
            target_motion_half_period_microseconds);
    }

    return target_motion_amplitude_pixels - (int)((phase - target_motion_half_period_microseconds) *
        (uint64_t)(2 * target_motion_amplitude_pixels) / target_motion_half_period_microseconds);
}

/// @brief Horizontal centre of one moving pumpkin on the stand.
static int kct_guition_witch_target_x(unsigned int index, uint64_t now)
{
    return KCT_WITCH_TARGET_FIRST_X + (int)index * KCT_WITCH_TARGET_SPACING +
        kct_guition_witch_target_offset(now, index);
}

/// @brief Update moving pumpkin centres.
static void kct_guition_witch_update_target_positions(kct_guition_witch_scene *scene, uint64_t now)
{
    for(unsigned int index = 0u; index < KCT_WITCH_TARGETS; index++)
    {
        scene->target_positions[index] = kct_guition_witch_target_x(index, now);
    }
}

/// @brief Trace the spell ray in small increments and stop at the first standing target.
static void kct_guition_witch_cast(kct_guition_witch_scene *scene, uint64_t now)
{
    scene->power = kct_guition_witch_power(now - scene->phase_microseconds);
    const int length_squared = scene->aim_x * scene->aim_x + scene->aim_y * scene->aim_y;
    int length = 1;
    while(length * length < length_squared)
    {
        length++;
    }

    const int range = (int)scene->power * 3;
    const int contact = KCT_WITCH_TARGET_RADIUS + KCT_WITCH_BOLT_RADIUS;
    scene->target_x = KCT_WITCH_BOLT_X;
    scene->target_y = KCT_WITCH_BOLT_Y;
    scene->hit_target = -1;
    scene->planned_outcome = KCT_WITCH_SHORT;
    int travelled = 0;
    for(int step = 1; step <= range; step++)
    {
        const int x = KCT_WITCH_BOLT_X + scene->aim_x * step / length;
        const int y = KCT_WITCH_BOLT_Y + scene->aim_y * step / length;
        if(x < 7 || x > 472 || y < 42)
        {
            scene->planned_outcome = KCT_WITCH_MISS;
            break;
        }
        scene->target_x = x;
        scene->target_y = y;
        travelled = step;

        if(y <= KCT_WITCH_TARGET_Y + contact)
        {
            scene->planned_outcome = KCT_WITCH_MISS;
        }

        for(unsigned int index = 0u; index < KCT_WITCH_TARGETS; index++)
        {
            if(scene->destroyed[index])
            {
                continue;
            }

            const int dx = x - scene->target_positions[index];
            const int dy = y - KCT_WITCH_TARGET_Y;

            if(dx * dx + dy * dy <= contact * contact)
            {
                scene->hit_target = (int)index;
                scene->hit_target_x = scene->target_positions[index];
                scene->planned_outcome = scene->power >= 45u ? KCT_WITCH_HIT : KCT_WITCH_WEAK;

                break;
            }
        }

        if(scene->hit_target >= 0)
        {
            break;
        }
    }
    // Flight duration follows the actual distance and power-dependent speed.
    const uint64_t speed = 100u + scene->power * 6u;
    scene->flight_microseconds = (uint64_t)travelled * 1000000u / speed;
    if(scene->flight_microseconds < 100000u)
    {
        scene->flight_microseconds = 100000u;
    }
    scene->phase_microseconds = now;
    scene->phase = KCT_WITCH_FLIGHT;
    scene->cast_events++;
}

/// @brief Resolve exactly one spell and blast at most one standing pumpkin.
static void kct_guition_witch_resolve(kct_guition_witch_scene *scene, uint64_t now)
{
    scene->outcome = scene->planned_outcome;
    if(scene->outcome == KCT_WITCH_HIT)
    {
        scene->destroyed[scene->hit_target] = true;
        scene->score++;
        scene->hit_events++;
    }
    scene->shots[scene->attempts++] = scene->outcome;
    scene->phase = KCT_WITCH_RESULT;
    scene->phase_microseconds = now;
}

/// @brief Advance the charge meter, spell and explosion timing using elapsed microseconds.
bool kct_guition_witch_scene_advance(kct_guition_witch_scene *scene, uint64_t now)
{
    if(now < scene->now_microseconds)
    {
        return false;
    }

    if(scene->phase == KCT_WITCH_READY || scene->phase == KCT_WITCH_CHARGING ||
        scene->phase == KCT_WITCH_FINISHED)
    {
        kct_guition_witch_update_target_positions(scene, now);
    }

    scene->now_microseconds = now;
    const uint64_t elapsed = now - scene->phase_microseconds;
    switch(scene->phase)
    {
        case KCT_WITCH_READY:
        {
            break;
        }
        case KCT_WITCH_CHARGING:
        {
            const unsigned int power = kct_guition_witch_power(elapsed);
            if(power != scene->power)
            {
                scene->power = power;
            }

            break;
        }
        case KCT_WITCH_FLIGHT:
        {
            const uint64_t flight = elapsed < scene->flight_microseconds ? elapsed :
                scene->flight_microseconds;
            const int x = KCT_WITCH_BOLT_X + (int)((int64_t)(scene->target_x -
                KCT_WITCH_BOLT_X) * (int64_t)flight / (int64_t)scene->flight_microseconds);
            const int y = KCT_WITCH_BOLT_Y + (int)((int64_t)(scene->target_y -
                KCT_WITCH_BOLT_Y) * (int64_t)flight / (int64_t)scene->flight_microseconds);
            scene->bolt_x = x;
            scene->bolt_y = y;
            if(flight == scene->flight_microseconds)
            {
                kct_guition_witch_resolve(scene, now);
            }

            break;
        }
        case KCT_WITCH_RESULT:
            if(elapsed >= result_duration_microseconds)
            {
                if(scene->attempts == KCT_WITCH_SHOTS)
                {
                    scene->phase = KCT_WITCH_FINISHED;
                }
                else
                {
                    kct_guition_witch_prepare(scene, now);
                }
            }
            break;
        case KCT_WITCH_FINISHED:
        {
            break;
        }
    }

    return true;
}

/// @brief Accept one gesture at a time; releasing the CAST button launches the spell.
void kct_guition_witch_scene_touch(kct_guition_witch_scene *scene,
    bool pressed, uint16_t x, uint16_t y, uint64_t now)
{
    if(now < scene->now_microseconds)
    {
        return;
    }

    kct_guition_witch_scene_advance(scene, now);

    if(pressed && !scene->touch_pressed)
    {
        const bool cast_pressed = x >= cast_rectangle.x_start && x < cast_rectangle.x_end &&
            y >= cast_rectangle.y_start && y < cast_rectangle.y_end;
        if(scene->phase == KCT_WITCH_FINISHED && cast_pressed)
        {
            const uint32_t casts = scene->cast_events, hits = scene->hit_events;
            kct_guition_witch_scene_initialize(scene, now);
            scene->cast_events = casts;
            scene->hit_events = hits;
        }
        else if(scene->phase == KCT_WITCH_READY)
        {
            if(cast_pressed)
            {
                scene->phase = KCT_WITCH_CHARGING;
                scene->phase_microseconds = now;
                scene->power = 0u;
            }
            else if(x < KCT_WITCH_WIDTH && y < KCT_WITCH_HEIGHT)
            {
                scene->aim_drag = kct_guition_witch_set_aim(scene, x, y);
            }
        }
    }
    else if(pressed && scene->aim_drag && scene->phase == KCT_WITCH_READY &&
        x < KCT_WITCH_WIDTH && y < KCT_WITCH_HEIGHT)
    {
        kct_guition_witch_set_aim(scene, x, y);
    }
    else if(!pressed && scene->touch_pressed)
    {
        if(scene->phase == KCT_WITCH_CHARGING)
        {
            kct_guition_witch_cast(scene, now);
        }
        scene->aim_drag = false;
    }
    scene->touch_pressed = pressed;
}

/// @brief Explosion animation frame; -1 means no active explosion.
int kct_guition_witch_explosion_frame(const kct_guition_witch_scene *scene)
{
    if(scene->phase != KCT_WITCH_RESULT || scene->outcome != KCT_WITCH_HIT)
    {
        return -1;
    }

    const uint64_t elapsed = scene->now_microseconds - scene->phase_microseconds;
    return elapsed < 600000u ? (int)(elapsed / 100000u) : -1;
}

bool kct_guition_witch_charge_rising(const kct_guition_witch_scene *scene)
{
    return scene->phase == KCT_WITCH_CHARGING &&
        (scene->now_microseconds - scene->phase_microseconds) % 2000000u < 1000000u;
}

// End of file.
