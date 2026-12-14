///
/// @file kct_guition_football_scene.c
///
/// @brief Move and collide football sprites, track completed frames and render changed RGB565 tiles.
///
/// License: GPL-3.0-or-later
///

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "kct_guition_football_scene.h"

static const kct_guition_football_rectangle fps_rectangle = {8, 8, 156, 48};
static const kct_guition_football_rectangle count_rectangle = {164, 8, 306, 48};
static const kct_guition_football_rectangle minus_rectangle = {368, 8, 416, 48};
static const kct_guition_football_rectangle plus_rectangle = {424, 8, 472, 48};

// Original 33 x 33 pixel-art football. A dot is transparent.
static const char football_sprite[KCT_FOOTBALL_DIAMETER][KCT_FOOTBALL_DIAMETER + 1] =
{
    "...............kkk...............",
    "...........kkkkkkkkkkk...........",
    ".........kwkkkkkkkkkkkwk.........",
    ".......kwwwkkkkkkkkkkkwwwk.......",
    "......kwwwwwwkkkkkkkwwwwwwk......",
    ".....wwwwwwwwwkkkkkwwwwwwwww.....",
    "....kwwwwwwwwwwwkwwwwwwwwwwwk....",
    "...kkkwwwwwwwwwwswwwwwwwwwwkkk...",
    "...kkkwwwwwwwwwwswwwwwwwwwwkkk...",
    "..kkkkwwwwwwwwwwswwwwwwwwwwkkkk..",
    "..kkkkwwwwwwwwwwkwwwwwwwwwwkkkk..",
    ".kkkkkkwwwwwwwwkkkwwwwwwwwkkkkkk.",
    ".kkkkkkwwwwwwkkkkkkkwwwwwwkkkkkk.",
    ".kkkkkksswwwkkkkkkkkkwwwsskkkkkk.",
    ".kkkkkwwwskkkkkkkkkkkkkswwwkkkkk.",
    "kkkkkwwwwwkkkkkkkkkkkkkwwwwwkkkkk",
    "kkkkwwwwwwwkkkkkkkkkkkwwwwwwwkkkk",
    "kwkwwwwwwwwkkkkkkkkkkkwwwwwwwsksk",
    ".wwwwwwwwwwkkkkkkkkkkkwwwwwwwsss.",
    ".wwwwwwwwwwkkkkkkkkkkkwwwwwwwsss.",
    ".kwwwwwwwwwwkkkkkkkkkwwwwwwwwssk.",
    ".kwwwwwwwwwwkkkkkkkkkwwwwwwwsssk.",
    "..wwwwwwwwwswwwwwwwwwswwwwwwsss..",
    "..kwwwwwwwwswwwwwwwwwswwwwwsssk..",
    "...wkkkkkkkwwwwwwwwwwwkkkkkkks...",
    "...kkkkkkkkwwwwwwwwwwwkkkkkkkk...",
    "....kkkkkkkkwwwwwwwwwkkkkkkkk....",
    ".....kkkkkkkwwwwwwwwwkkkkkkk.....",
    "......kkkkkkkwwwwwwwkkkkkkk......",
    ".......kkkkkkssssssskkkkkk.......",
    ".........kkkssssssssskkk.........",
    "...........kkssssssskk...........",
    "...............kkk...............",
};

/// @brief Mark all tiles touched by an inclusive sprite or half-open UI rectangle.
static void kct_guition_football_mark(kct_guition_football_scene *scene,
    kct_guition_football_rectangle rectangle)
{
    if(rectangle.x_start < 0)
    {
        rectangle.x_start = 0;
    }

    if(rectangle.y_start < 0)
    {
        rectangle.y_start = 0;
    }

    if(rectangle.x_end > KCT_FOOTBALL_WIDTH)
    {
        rectangle.x_end = KCT_FOOTBALL_WIDTH;
    }

    if(rectangle.y_end > KCT_FOOTBALL_HEIGHT)
    {
        rectangle.y_end = KCT_FOOTBALL_HEIGHT;
    }

    if(rectangle.x_start >= rectangle.x_end ||
        rectangle.y_start >= rectangle.y_end)
    {
        return;
    }

    for(int y = rectangle.y_start / KCT_FOOTBALL_TILE_HEIGHT;
        y <= (rectangle.y_end - 1) / KCT_FOOTBALL_TILE_HEIGHT; y++)
    {
        for(int x = rectangle.x_start / KCT_FOOTBALL_TILE_WIDTH;
            x <= (rectangle.x_end - 1) / KCT_FOOTBALL_TILE_WIDTH; x++)
        {
            scene->dirty_tiles[y][x] = true;
        }
    }
}

/// @brief Determine the pixel bounds of the entire sprite, not just its centre.
static kct_guition_football_rectangle kct_guition_football_bounds(
    const kct_guition_football *football)
{
    const int x = football->x_position / KCT_FOOTBALL_POSITION_SCALE;
    const int y = football->y_position / KCT_FOOTBALL_POSITION_SCALE;

    return (kct_guition_football_rectangle){x - KCT_FOOTBALL_RADIUS,
        y - KCT_FOOTBALL_RADIUS, x + KCT_FOOTBALL_RADIUS + 1,
        y + KCT_FOOTBALL_RADIUS + 1};
}

/// @brief Update the count and both button enabled states.
static void kct_guition_football_mark_controls(kct_guition_football_scene *scene)
{
    kct_guition_football_mark(scene, count_rectangle);
    kct_guition_football_mark(scene, minus_rectangle);
    kct_guition_football_mark(scene, plus_rectangle);
}

/// @brief Check for an occupied spawn location using the circular sprite footprint.
static bool kct_guition_football_spawn_available(const kct_guition_football_scene *scene,
    int32_t x_position, int32_t y_position)
{
    const int64_t diameter = 2LL * KCT_FOOTBALL_RADIUS * KCT_FOOTBALL_POSITION_SCALE;
    for(size_t index = 0u; index < scene->football_count; index++) {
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
static bool kct_guition_football_find_spawn(const kct_guition_football_scene *scene,
    kct_guition_football *football)
{
    if(kct_guition_football_spawn_available(scene, football->x_position, football->y_position))
    {
        return true;
    }

    // A finer fallback grid avoids introducing an overlapping ball into a crowded scene.
    const int grid_spacing_pixels = 8;
    for(int y = KCT_FOOTBALL_RADIUS; y < KCT_FOOTBALL_HEIGHT - KCT_FOOTBALL_RADIUS;
        y += grid_spacing_pixels)
    {
        for(int x = KCT_FOOTBALL_RADIUS; x < KCT_FOOTBALL_WIDTH - KCT_FOOTBALL_RADIUS;
            x += grid_spacing_pixels)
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
    football->x_position = (int32_t)(KCT_FOOTBALL_RADIUS +
        (224u + sequence * 73u) % (KCT_FOOTBALL_WIDTH - 2u * KCT_FOOTBALL_RADIUS)) *
        KCT_FOOTBALL_POSITION_SCALE;
    football->y_position = (int32_t)(KCT_FOOTBALL_RADIUS +
        (120u + sequence * 43u) % (KCT_FOOTBALL_HEIGHT - 2u * KCT_FOOTBALL_RADIUS)) *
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
    kct_guition_football_mark(scene, kct_guition_football_bounds(football));
    kct_guition_football_mark_controls(scene);

    return true;
}

/// @brief Remove the newest ball and mark its old pixels for restoration.
bool kct_guition_football_scene_remove(kct_guition_football_scene *scene)
{
    if(scene->football_count == 0u)
    {
        return false;
    }

    scene->football_count--;
    kct_guition_football_mark(scene,
        kct_guition_football_bounds(&scene->footballs[scene->football_count]));
    kct_guition_football_mark_controls(scene);

    return true;
}

/// @brief Begin with one football and one full-screen redraw.
void kct_guition_football_scene_initialize(kct_guition_football_scene *scene,
    uint64_t now_microseconds)
{
    memset(scene, 0, sizeof(*scene));
    scene->fps_start_microseconds = now_microseconds;
    kct_guition_football_scene_add(scene);
    kct_guition_football_mark(scene, (kct_guition_football_rectangle){0, 0,
        KCT_FOOTBALL_WIDTH, KCT_FOOTBALL_HEIGHT});
}

/// @brief Test a logical touch coordinate against a half-open button rectangle.
static bool kct_guition_football_contains(kct_guition_football_rectangle rectangle,
    uint16_t x_position, uint16_t y_position)
{
    return x_position >= rectangle.x_start && x_position < rectangle.x_end &&
        y_position >= rectangle.y_start && y_position < rectangle.y_end;
}

/// @brief Accept one action per contact; holding or dragging never autorepeats.
void kct_guition_football_scene_touch(kct_guition_football_scene *scene,
    bool pressed, uint16_t x_position, uint16_t y_position)
{
    if(pressed && !scene->touch_pressed)
    {
        if(kct_guition_football_contains(plus_rectangle, x_position, y_position))
        {
            kct_guition_football_scene_add(scene);
        }
        else if(kct_guition_football_contains(minus_rectangle, x_position, y_position))
        {
            kct_guition_football_scene_remove(scene);
        }
    }
    scene->touch_pressed = pressed;
}

/// @brief Reflect overshoot at the wall; reverse velocity even at an exact boundary.
static void kct_guition_football_advance_axis(int32_t *position, int32_t *velocity,
    int extent, uint64_t elapsed_microseconds)
{
    const int32_t minimum = KCT_FOOTBALL_RADIUS * KCT_FOOTBALL_POSITION_SCALE;
    const int32_t maximum = (extent - 1 - KCT_FOOTBALL_RADIUS) * KCT_FOOTBALL_POSITION_SCALE;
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
    const int32_t maximum = (extent - 1 - KCT_FOOTBALL_RADIUS) * KCT_FOOTBALL_POSITION_SCALE;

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
    const int32_t diameter = 2 * KCT_FOOTBALL_RADIUS * KCT_FOOTBALL_POSITION_SCALE;
    const int32_t x_distance = second->x_position - first->x_position;
    const int32_t y_distance = second->y_position - first->y_position;

    // Reject most pairs before doing floating-point calculations.
    if(x_distance < -diameter || x_distance > diameter || y_distance < -diameter ||
        y_distance > diameter)
    {
        return false;
    }
    const float x_pixels = (float)x_distance / KCT_FOOTBALL_POSITION_SCALE;
    const float y_pixels = (float)y_distance / KCT_FOOTBALL_POSITION_SCALE;
    const float squared_distance = x_pixels * x_pixels + y_pixels * y_pixels;
    const float contact_distance = 2.0f * KCT_FOOTBALL_RADIUS;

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
        const float correction = (contact_distance - distance + 0.002f) *
            0.5f * KCT_FOOTBALL_POSITION_SCALE;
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
    uint64_t step = remaining_microseconds < maximum_step_microseconds ?
        remaining_microseconds : maximum_step_microseconds;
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

/// @brief Move using elapsed real time and solve ball contacts before marking final dirty tiles.
bool kct_guition_football_scene_advance(kct_guition_football_scene *scene,
    uint64_t elapsed_microseconds)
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

    kct_guition_football_rectangle previous[KCT_FOOTBALL_MAX_COUNT];
    for(size_t index = 0u; index < scene->football_count; index++)
    {
        previous[index] = kct_guition_football_bounds(&scene->footballs[index]);
    }

    while(elapsed_microseconds != 0u) {
        const uint64_t step = kct_guition_football_physics_step(scene, elapsed_microseconds);
        for(size_t index = 0u; index < scene->football_count; index++)
        {
            kct_guition_football *football = &scene->footballs[index];
            kct_guition_football_advance_axis(&football->x_position, &football->x_velocity,
                KCT_FOOTBALL_WIDTH, step);
            kct_guition_football_advance_axis(&football->y_position, &football->y_velocity,
                KCT_FOOTBALL_HEIGHT, step);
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
    for(size_t index = 0u; index < scene->football_count; index++) {
        const kct_guition_football_rectangle current = kct_guition_football_bounds(&scene->footballs[index]);
        if(previous[index].x_start != current.x_start || previous[index].y_start != current.y_start) {
            kct_guition_football_mark(scene, previous[index]);
            kct_guition_football_mark(scene, current);
            changed = true;
        }
    }
    return changed;
}

/// @brief Count a frame only after all of its dirty rectangles were transmitted.
void kct_guition_football_scene_frame_completed(kct_guition_football_scene *scene)
{
    if(scene->frames_completed < UINT32_MAX)
    {
        scene->frames_completed++;
    }
}

/// @brief Calculate the frame rate using completed frames and elapsed time in microseconds.
bool kct_guition_football_scene_update_fps(kct_guition_football_scene *scene,
    uint64_t now_microseconds)
{
    if(now_microseconds < scene->fps_start_microseconds)
    {
        scene->fps_start_microseconds = now_microseconds;
        scene->frames_completed = 0u;
        scene->frames_per_second = 0u;
        kct_guition_football_mark(scene, fps_rectangle);
        return true;
    }

    const uint64_t elapsed = now_microseconds - scene->fps_start_microseconds;
    if(elapsed < 1000000u)
    {
        return false;
    }

    const uint32_t fps = (uint32_t)(((uint64_t)scene->frames_completed * 1000000u) / elapsed);
    if(fps != scene->frames_per_second)
    {
        scene->frames_per_second = fps;
        kct_guition_football_mark(scene, fps_rectangle);
    }
    scene->frames_completed = 0u;
    scene->fps_start_microseconds = now_microseconds;
    return true;
}

/// @brief Combine adjacent changed tiles into one packed horizontal transfer.
bool kct_guition_football_scene_next_dirty(const kct_guition_football_scene *scene,
    kct_guition_football_rectangle *rectangle)
{
    for(int y = 0; y < KCT_FOOTBALL_TILE_ROWS; y++)
    {
        for(int x = 0; x < KCT_FOOTBALL_TILE_COLUMNS; x++)
        {
            if(scene->dirty_tiles[y][x])
            {
                int end = x + 1;
                while(end < KCT_FOOTBALL_TILE_COLUMNS && scene->dirty_tiles[y][end])
                {
                    end++;
                }

                *rectangle = (kct_guition_football_rectangle){x * KCT_FOOTBALL_TILE_WIDTH,
                    y * KCT_FOOTBALL_TILE_HEIGHT, end * KCT_FOOTBALL_TILE_WIDTH,
                    (y + 1) * KCT_FOOTBALL_TILE_HEIGHT};
                return true;
            }
        }
    }
    return false;
}

/// @brief Acknowledge only a rectangle that was successfully transmitted.
void kct_guition_football_scene_clear_dirty(kct_guition_football_scene *scene,
    const kct_guition_football_rectangle *rectangle)
{
    for(int y = rectangle->y_start / KCT_FOOTBALL_TILE_HEIGHT;
        y < rectangle->y_end / KCT_FOOTBALL_TILE_HEIGHT; y++)
    {
        for(int x = rectangle->x_start / KCT_FOOTBALL_TILE_WIDTH;
            x < rectangle->x_end / KCT_FOOTBALL_TILE_WIDTH; x++)
        {
            scene->dirty_tiles[y][x] = false;
        }
    }
}

/// @brief Put one pixel into a tightly packed and clipped tile buffer.
static void kct_guition_football_pixel(const kct_guition_football_rectangle *clip,
    uint16_t *pixels, int x, int y, uint16_t colour)
{
    if(x >= clip->x_start && x < clip->x_end && y >= clip->y_start && y < clip->y_end)
    {
        const size_t width = (size_t)(clip->x_end - clip->x_start);
        pixels[(size_t)(y - clip->y_start) * width + (size_t)(x - clip->x_start)] = colour;
    }
}

/// @brief Fill the intersection of a rectangle and the render tile.
static void kct_guition_football_fill(const kct_guition_football_rectangle *clip,
    uint16_t *pixels, kct_guition_football_rectangle rectangle, uint16_t colour)
{
    const int x_start = rectangle.x_start > clip->x_start ? rectangle.x_start : clip->x_start;
    const int y_start = rectangle.y_start > clip->y_start ? rectangle.y_start : clip->y_start;
    const int x_end = rectangle.x_end < clip->x_end ? rectangle.x_end : clip->x_end;
    const int y_end = rectangle.y_end < clip->y_end ? rectangle.y_end : clip->y_end;
    for(int y = y_start; y < y_end; y++)
    {
        for(int x = x_start; x < x_end; x++)
        {
            kct_guition_football_pixel(clip, pixels, x, y, colour);
        }
    }
}

/// @brief Draw only opaque sprite pixels, with overlap resolved by draw order.
static void kct_guition_football_draw_sprite(const kct_guition_football_rectangle *clip,
    uint16_t *pixels, const kct_guition_football *football)
{
    const kct_guition_football_rectangle bounds = kct_guition_football_bounds(football);
    const int x_start = bounds.x_start > clip->x_start ? bounds.x_start : clip->x_start;
    const int y_start = bounds.y_start > clip->y_start ? bounds.y_start : clip->y_start;
    const int x_end = bounds.x_end < clip->x_end ? bounds.x_end : clip->x_end;
    const int y_end = bounds.y_end < clip->y_end ? bounds.y_end : clip->y_end;
    for(int y = y_start; y < y_end; y++)
    {
        for(int x = x_start; x < x_end; x++)
        {
            const char pixel = football_sprite[y - bounds.y_start][x - bounds.x_start];
            if(pixel != '.')
            {
                const uint16_t colour = pixel == 'w' ? 0xffffu : (pixel == 's' ? 0xad75u : 0x1082u);
                kct_guition_football_pixel(clip, pixels, x, y, colour);
            }
        }
    }
}

/// @brief Compact 5 x 7 glyphs for the two counters.
static const uint8_t *kct_guition_football_glyph(char character)
{
    static const uint8_t glyphs[][7] =
    {
        {14,17,19,21,25,17,14}, {4,12,4,4,4,4,14}, {14,17,1,2,4,8,31},
        {30,1,1,14,1,1,30}, {2,6,10,18,31,2,2}, {31,16,16,30,1,1,30},
        {14,16,16,30,17,17,14}, {31,1,2,4,8,8,8}, {14,17,17,14,17,17,14},
        {14,17,17,15,1,1,14}, {31,16,16,30,16,16,16}, {30,17,17,30,16,16,16},
        {15,16,16,14,1,1,30}, {30,17,17,30,17,17,30}, {14,17,17,31,17,17,17},
        {16,16,16,16,16,16,31}, {0,0,4,0,4,0,0}, {0,0,0,0,0,0,0}
    };

    if(character >= '0' && character <= '9')
    {
        return glyphs[character - '0'];
    }

    switch(character)
    {
        case 'F': return glyphs[10];
        case 'P': return glyphs[11];
        case 'S': return glyphs[12];
        case 'B': return glyphs[13];
        case 'A': return glyphs[14];
        case 'L': return glyphs[15];
        case ':': return glyphs[16];
        default: return glyphs[17];
    }
}

/// @brief Render legible 2x scaled text without fonts or external dependencies.
static void kct_guition_football_text(const kct_guition_football_rectangle *clip,
    uint16_t *pixels, int x, int y, const char *text)
{
    for(size_t index = 0u; text[index] != '\0'; index++, x += 12)
    {
        const uint8_t *glyph = kct_guition_football_glyph(text[index]);
        for(int row = 0; row < 7; row++)
        {
            for(int column = 0; column < 5; column++)
            {
                if((glyph[row] & (1u << (4 - column))) != 0u)
                {
                    const int x_start = x + column * 2;
                    const int y_start = y + row * 2;
                    kct_guition_football_fill(clip, pixels,
                        (kct_guition_football_rectangle){x_start, y_start, x_start + 2,
                            y_start + 2}, 0xffffu);
                }
            }
        }
    }
}

/// @brief Draw a bordered control or counter panel above the footballs.
static void kct_guition_football_panel(const kct_guition_football_rectangle *clip,
    uint16_t *pixels, kct_guition_football_rectangle rectangle, uint16_t colour)
{
    kct_guition_football_fill(clip, pixels, rectangle, 0xbdf7u);
    rectangle.x_start += 2;
    rectangle.y_start += 2;
    rectangle.x_end -= 2;
    rectangle.y_end -= 2;
    kct_guition_football_fill(clip, pixels, rectangle, colour);
}

/// @brief Draw the visible, tappable overlay, including disabled button states.
static void kct_guition_football_controls(const kct_guition_football_scene *scene,
    const kct_guition_football_rectangle *clip, uint16_t *pixels)
{
    char fps_text[16];
    char count_text[16];
    const unsigned int display_fps = scene->frames_per_second > 999u ? 999u :
        (unsigned int)scene->frames_per_second;
    snprintf(fps_text, sizeof(fps_text), "FPS:%3u", display_fps);
    snprintf(count_text, sizeof(count_text), "BALLS:%2u", (unsigned int)scene->football_count);

    kct_guition_football_panel(clip, pixels, fps_rectangle, 0x18e3u);
    kct_guition_football_panel(clip, pixels, count_rectangle, 0x18e3u);
    kct_guition_football_text(clip, pixels, 20, 21, fps_text);
    kct_guition_football_text(clip, pixels, 176, 21, count_text);
    kct_guition_football_panel(clip, pixels, minus_rectangle,
        scene->football_count > 0u ? 0x294du : 0x4208u);
    kct_guition_football_panel(clip, pixels, plus_rectangle,
        scene->football_count < KCT_FOOTBALL_MAX_COUNT ? 0x294du : 0x4208u);
    kct_guition_football_fill(clip, pixels, (kct_guition_football_rectangle){380, 25, 404, 31}, 0xffffu);
    kct_guition_football_fill(clip, pixels, (kct_guition_football_rectangle){436, 25, 460, 31}, 0xffffu);
    kct_guition_football_fill(clip, pixels, (kct_guition_football_rectangle){445, 16, 451, 40}, 0xffffu);
}

/// @brief Restore the pitch, composite all overlapping sprites, then paint the HUD.
bool kct_guition_football_scene_render(const kct_guition_football_scene *scene,
    const kct_guition_football_rectangle *rectangle, uint16_t *pixels,
    size_t pixel_capacity)
{
    if(scene == NULL || rectangle == NULL || pixels == NULL || rectangle->x_start < 0 ||
        rectangle->y_start < 0 || rectangle->x_end > KCT_FOOTBALL_WIDTH ||
        rectangle->y_end > KCT_FOOTBALL_HEIGHT || rectangle->x_start >= rectangle->x_end ||
        rectangle->y_start >= rectangle->y_end)
    {
        return false;
    }
    const size_t width = (size_t)(rectangle->x_end - rectangle->x_start);
    const size_t height = (size_t)(rectangle->y_end - rectangle->y_start);
    if(width * height > pixel_capacity)
    {
        return false;
    }

    for(int y = rectangle->y_start; y < rectangle->y_end; y++)
    {
        for(int x = rectangle->x_start; x < rectangle->x_end; x++)
        {
            // Alternating vertical grass stripes are restored on every dirty tile.
            pixels[(size_t)(y - rectangle->y_start) * width +
                (size_t)(x - rectangle->x_start)] = ((x / 48) & 1) == 0 ? 0x13a7u : 0x1386u;
        }
    }
    for(size_t index = 0u; index < scene->football_count; index++)
    {
        kct_guition_football_draw_sprite(rectangle, pixels, &scene->footballs[index]);
    }

    if(rectangle->y_start < 48)
    {
        kct_guition_football_controls(scene, rectangle, pixels);
    }

    return true;
}

// End of file.
