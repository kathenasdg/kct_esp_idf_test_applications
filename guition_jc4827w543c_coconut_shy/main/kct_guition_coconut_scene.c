///
/// @file kct_guition_coconut_scene.c
///
/// @brief Coconut shy mechanics and incremental RGB565 rendering.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kct_guition_coconut_scene.h"

static const kct_guition_coconut_rectangle fps_rectangle = {378, 0, 480, 34};
static const kct_guition_coconut_rectangle score_rectangle = {0, 0, 378, 34};
static const kct_guition_coconut_rectangle control_rectangle = {0, 232, 480, 272};
static const kct_guition_coconut_rectangle throw_rectangle = {354, 234, 476, 268};
static const kct_guition_coconut_rectangle aim_rectangle = {183, 142, 298, 204};
static const kct_guition_coconut_rectangle message_rectangle = {106, 126, 374, 153};
static const kct_guition_coconut_rectangle target_motion_rectangle = {0, 75, 480, 126};
static const uint64_t result_duration_microseconds = 1200000u;
static const uint64_t charge_rise_microseconds = 1000000u;
static const uint64_t target_motion_half_period_microseconds = 800000u;
static const int target_motion_amplitude_pixels = 12;

static void kct_guition_coconut_update_target_positions(kct_guition_coconut_scene *scene, uint64_t now);

/// @brief Mark all tiles touched by an inclusive sprite or half-open UI rectangle.
static void kct_guition_coconut_mark(kct_guition_coconut_scene *scene, kct_guition_coconut_rectangle rectangle)
{
    if(rectangle.x_start < 0)
    {
        rectangle.x_start = 0;
    }

    if(rectangle.y_start < 0)
    {
        rectangle.y_start = 0;
    }

    if(rectangle.x_end > KCT_COCONUT_WIDTH)
    {
        rectangle.x_end = KCT_COCONUT_WIDTH;
    }

    if(rectangle.y_end > KCT_COCONUT_HEIGHT)
    {
        rectangle.y_end = KCT_COCONUT_HEIGHT;
    }

    if(rectangle.x_start >= rectangle.x_end || rectangle.y_start >= rectangle.y_end)
    {
        return;
    }

    for(int y = rectangle.y_start / KCT_COCONUT_TILE_HEIGHT; y <= (rectangle.y_end - 1) / KCT_COCONUT_TILE_HEIGHT; y++)
    {
        for(int x = rectangle.x_start / KCT_COCONUT_TILE_WIDTH; x <= (rectangle.x_end - 1) / KCT_COCONUT_TILE_WIDTH;
            x++)
        {
            scene->dirty_tiles[y][x] = true;
        }
    }
}

/// @brief Mark old and new object locations for background restoration.
static void kct_guition_coconut_mark_ball(kct_guition_coconut_scene *scene)
{
    kct_guition_coconut_mark(scene,
        (kct_guition_coconut_rectangle){scene->ball_x - 9, scene->ball_y - 9, scene->ball_x + 10, scene->ball_y + 10});
}

static void kct_guition_coconut_move_ball(kct_guition_coconut_scene *scene, int x, int y)
{
    if(x != scene->ball_x || y != scene->ball_y)
    {
        kct_guition_coconut_mark_ball(scene);
        scene->ball_x = x;
        scene->ball_y = y;
        kct_guition_coconut_mark_ball(scene);
    }
}

/// @brief Prepare a new throw while preserving knocked-down targets and score.
static void kct_guition_coconut_prepare(kct_guition_coconut_scene *scene, uint64_t now)
{
    kct_guition_coconut_mark(scene, aim_rectangle);
    kct_guition_coconut_mark(scene, message_rectangle);
    kct_guition_coconut_mark(scene, score_rectangle);
    kct_guition_coconut_mark(scene, control_rectangle);
    kct_guition_coconut_move_ball(scene, KCT_COCONUT_BALL_X, KCT_COCONUT_BALL_Y);
    scene->phase = KCT_COCONUT_READY;
    scene->outcome = KCT_COCONUT_PENDING;
    scene->power = 0u;
    scene->aim_x = -12;
    scene->aim_y = -50;
    scene->phase_microseconds = now;
    scene->aim_drag = false;
    scene->hit_target = -1;
    scene->hit_target_x = 0;
    scene->fall_offset = 0;
    kct_guition_coconut_update_target_positions(scene, now);
}

void kct_guition_coconut_scene_initialize(kct_guition_coconut_scene *scene, uint64_t now)
{
    memset(scene, 0, sizeof(*scene));
    scene->now_microseconds = now;
    scene->fps_start_microseconds = now;
    kct_guition_coconut_prepare(scene, now);
    kct_guition_coconut_mark(scene, (kct_guition_coconut_rectangle){0, 0, KCT_COCONUT_WIDTH, KCT_COCONUT_HEIGHT});
}

/// @brief Direction is a ray from the ball through a point on the upper semicircle.
static bool kct_guition_coconut_set_aim(kct_guition_coconut_scene *scene, int x, int y)
{
    const int dx = x - KCT_COCONUT_BALL_X;
    const int dy = y - KCT_COCONUT_BALL_Y;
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
    const int aim_x = dx * KCT_COCONUT_AIM_RADIUS / distance;
    const int aim_y = dy * KCT_COCONUT_AIM_RADIUS / distance;
    if(aim_x != scene->aim_x || aim_y != scene->aim_y)
    {
        scene->aim_x = aim_x;
        scene->aim_y = aim_y;
        kct_guition_coconut_mark(scene, aim_rectangle);
    }

    return true;
}

/// @brief A triangular 0-100-0 power meter, one second in each direction.
static unsigned int kct_guition_coconut_power(uint64_t elapsed)
{
    const uint64_t cycle = elapsed % (2u * charge_rise_microseconds);
    const uint64_t rise = cycle <= charge_rise_microseconds ? cycle : 2u * charge_rise_microseconds - cycle;
    return (unsigned int)(rise * 100u / charge_rise_microseconds);
}

/// @brief Oscillating horizontal offset for one coconut target.
static int kct_guition_coconut_target_offset(uint64_t now, unsigned int index)
{
    const uint64_t phase = (now + (uint64_t)index * 170000u) % (2u * target_motion_half_period_microseconds);
    if(phase < target_motion_half_period_microseconds)
    {
        return -target_motion_amplitude_pixels +
            (int)(phase * (uint64_t)(2 * target_motion_amplitude_pixels) / target_motion_half_period_microseconds);
    }

    return target_motion_amplitude_pixels -
        (int)((phase - target_motion_half_period_microseconds) * (uint64_t)(2 * target_motion_amplitude_pixels) /
            target_motion_half_period_microseconds);
}

/// @brief Horizontal centre of one moving coconut on the stand.
static int kct_guition_coconut_target_x(unsigned int index, uint64_t now)
{
    return KCT_COCONUT_TARGET_FIRST_X + (int)index * KCT_COCONUT_TARGET_SPACING +
        kct_guition_coconut_target_offset(now, index);
}

/// @brief Update moving coconut centres and mark the complete band if any moved.
static void kct_guition_coconut_update_target_positions(kct_guition_coconut_scene *scene, uint64_t now)
{
    bool changed = false;
    for(unsigned int index = 0u; index < KCT_COCONUT_TARGETS; index++)
    {
        const int x = kct_guition_coconut_target_x(index, now);
        if(scene->target_positions[index] != x)
        {
            scene->target_positions[index] = x;
            changed = true;
        }
    }

    if(changed)
    {
        kct_guition_coconut_mark(scene, target_motion_rectangle);
    }
}

/// @brief Mark the complete target-motion band, including the fall area.
static void kct_guition_coconut_mark_target(kct_guition_coconut_scene *scene)
{
    kct_guition_coconut_mark(scene, target_motion_rectangle);
}

/// @brief Trace the throw ray in small increments and stop at the first standing target.
static void kct_guition_coconut_throw(kct_guition_coconut_scene *scene, uint64_t now)
{
    scene->power = kct_guition_coconut_power(now - scene->phase_microseconds);
    const int length_squared = scene->aim_x * scene->aim_x + scene->aim_y * scene->aim_y;
    int length = 1;
    while(length * length < length_squared)
    {
        length++;
    }

    const int range = (int)scene->power * 3;
    const int contact = KCT_COCONUT_TARGET_RADIUS + KCT_COCONUT_BALL_RADIUS;
    scene->target_x = KCT_COCONUT_BALL_X;
    scene->target_y = KCT_COCONUT_BALL_Y;
    scene->hit_target = -1;
    scene->planned_outcome = KCT_COCONUT_SHORT;
    int travelled = 0;
    for(int step = 1; step <= range; step++)
    {
        const int x = KCT_COCONUT_BALL_X + scene->aim_x * step / length;
        const int y = KCT_COCONUT_BALL_Y + scene->aim_y * step / length;
        if(x < 7 || x > 472 || y < 42)
        {
            scene->planned_outcome = KCT_COCONUT_MISS;
            break;
        }
        scene->target_x = x;
        scene->target_y = y;
        travelled = step;

        if(y <= KCT_COCONUT_TARGET_Y + contact)
        {
            scene->planned_outcome = KCT_COCONUT_MISS;
        }

        for(unsigned int index = 0u; index < KCT_COCONUT_TARGETS; index++)
        {
            if(scene->knocked_down[index])
            {
                continue;
            }

            const int dx = x - scene->target_positions[index];
            const int dy = y - KCT_COCONUT_TARGET_Y;

            if(dx * dx + dy * dy <= contact * contact)
            {
                scene->hit_target = (int)index;
                scene->hit_target_x = scene->target_positions[index];
                scene->planned_outcome = scene->power >= 45u ? KCT_COCONUT_HIT : KCT_COCONUT_WEAK;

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
    scene->phase = KCT_COCONUT_FLIGHT;

    kct_guition_coconut_mark(scene, aim_rectangle);
    kct_guition_coconut_mark(scene, control_rectangle);
}

/// @brief Resolve exactly one throw and knock down at most one standing coconut.
static void kct_guition_coconut_resolve(kct_guition_coconut_scene *scene, uint64_t now)
{
    scene->outcome = scene->planned_outcome;
    if(scene->outcome == KCT_COCONUT_HIT)
    {
        scene->knocked_down[scene->hit_target] = true;
        scene->score++;
        scene->fall_offset = 0;
        kct_guition_coconut_mark_target(scene);
    }
    scene->shots[scene->attempts++] = scene->outcome;
    scene->phase = KCT_COCONUT_RESULT;
    scene->phase_microseconds = now;

    kct_guition_coconut_mark(scene, score_rectangle);
    kct_guition_coconut_mark(scene, control_rectangle);
    kct_guition_coconut_mark(scene, message_rectangle);
}

/// @brief Advance the power meter, throw and target fall using elapsed microseconds.
bool kct_guition_coconut_scene_advance(kct_guition_coconut_scene *scene, uint64_t now)
{
    if(now < scene->now_microseconds)
    {
        return false;
    }

    if(scene->phase == KCT_COCONUT_READY || scene->phase == KCT_COCONUT_CHARGING ||
        scene->phase == KCT_COCONUT_FINISHED)
    {
        kct_guition_coconut_update_target_positions(scene, now);
    }

    scene->now_microseconds = now;
    const uint64_t elapsed = now - scene->phase_microseconds;
    switch(scene->phase)
    {
        case KCT_COCONUT_READY:
        {
            break;
        }
        case KCT_COCONUT_CHARGING:
        {
            const unsigned int power = kct_guition_coconut_power(elapsed);
            if(power != scene->power)
            {
                scene->power = power;
                kct_guition_coconut_mark(scene, control_rectangle);
            }

            break;
        }
        case KCT_COCONUT_FLIGHT:
        {
            const uint64_t flight = elapsed < scene->flight_microseconds ? elapsed : scene->flight_microseconds;
            const int x = KCT_COCONUT_BALL_X +
                (int)((int64_t)(scene->target_x - KCT_COCONUT_BALL_X) * (int64_t)flight /
                    (int64_t)scene->flight_microseconds);
            const int y = KCT_COCONUT_BALL_Y +
                (int)((int64_t)(scene->target_y - KCT_COCONUT_BALL_Y) * (int64_t)flight /
                    (int64_t)scene->flight_microseconds);
            kct_guition_coconut_move_ball(scene, x, y);
            if(flight == scene->flight_microseconds)
            {
                kct_guition_coconut_resolve(scene, now);
            }

            break;
        }
        case KCT_COCONUT_RESULT:
            if(scene->outcome == KCT_COCONUT_HIT)
            {
                const int offset = elapsed >= 350000u ? 36 : (int)(elapsed * 36u / 350000u);
                if(offset != scene->fall_offset)
                {
                    scene->fall_offset = offset;
                    kct_guition_coconut_mark_target(scene);
                }
            }

            if(elapsed >= result_duration_microseconds)
            {
                if(scene->attempts == KCT_COCONUT_SHOTS)
                {
                    scene->phase = KCT_COCONUT_FINISHED;
                    kct_guition_coconut_mark(scene, message_rectangle);
                    kct_guition_coconut_mark(scene, control_rectangle);
                    kct_guition_coconut_mark(scene, score_rectangle);
                }
                else
                {
                    kct_guition_coconut_prepare(scene, now);
                }
            }
            break;
        case KCT_COCONUT_FINISHED:
        {
            break;
        }
    }

    kct_guition_coconut_rectangle rectangle = {0};
    return kct_guition_coconut_scene_next_dirty(scene, &rectangle);
}

/// @brief Accept one gesture at a time; releasing the throw button launches the ball.
void kct_guition_coconut_scene_touch(kct_guition_coconut_scene *scene, bool pressed, uint16_t x, uint16_t y,
    uint64_t now)
{
    if(now < scene->now_microseconds)
    {
        return;
    }

    kct_guition_coconut_scene_advance(scene, now);

    if(pressed && !scene->touch_pressed)
    {
        const bool throw_pressed = x >= throw_rectangle.x_start && x < throw_rectangle.x_end &&
            y >= throw_rectangle.y_start && y < throw_rectangle.y_end;
        if(scene->phase == KCT_COCONUT_FINISHED && throw_pressed)
        {
            kct_guition_coconut_scene_initialize(scene, now);
        }
        else if(scene->phase == KCT_COCONUT_READY)
        {
            if(throw_pressed)
            {
                scene->phase = KCT_COCONUT_CHARGING;
                scene->phase_microseconds = now;
                scene->power = 0u;
                kct_guition_coconut_mark(scene, control_rectangle);
            }
            else if(x < KCT_COCONUT_WIDTH && y < KCT_COCONUT_HEIGHT)
            {
                scene->aim_drag = kct_guition_coconut_set_aim(scene, x, y);
            }
        }
    }
    else if(pressed && scene->aim_drag && scene->phase == KCT_COCONUT_READY && x < KCT_COCONUT_WIDTH &&
        y < KCT_COCONUT_HEIGHT)
    {
        kct_guition_coconut_set_aim(scene, x, y);
    }
    else if(!pressed && scene->touch_pressed)
    {
        if(scene->phase == KCT_COCONUT_CHARGING)
        {
            kct_guition_coconut_throw(scene, now);
        }
        scene->aim_drag = false;
    }
    scene->touch_pressed = pressed;
}

/// @brief Count a frame only after all of its dirty rectangles were transmitted.
void kct_guition_coconut_scene_frame_completed(kct_guition_coconut_scene *scene)
{
    if(scene->frames_completed < UINT32_MAX)
    {
        scene->frames_completed++;
    }
}

/// @brief Calculate the frame rate using completed frames and elapsed time in microseconds.
bool kct_guition_coconut_scene_update_fps(kct_guition_coconut_scene *scene, uint64_t now_microseconds)
{
    if(now_microseconds < scene->fps_start_microseconds)
    {
        scene->fps_start_microseconds = now_microseconds;
        scene->frames_completed = 0u;
        scene->frames_per_second = 0u;
        kct_guition_coconut_mark(scene, fps_rectangle);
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
        kct_guition_coconut_mark(scene, fps_rectangle);
    }
    scene->frames_completed = 0u;
    scene->fps_start_microseconds = now_microseconds;

    return true;
}

/// @brief Combine adjacent changed tiles into one packed horizontal transfer.
bool kct_guition_coconut_scene_next_dirty(const kct_guition_coconut_scene *scene,
    kct_guition_coconut_rectangle *rectangle)
{
    for(int y = 0; y < KCT_COCONUT_TILE_ROWS; y++)
    {
        for(int x = 0; x < KCT_COCONUT_TILE_COLUMNS; x++)
        {
            if(scene->dirty_tiles[y][x])
            {
                int end = x + 1;
                while(end < KCT_COCONUT_TILE_COLUMNS && scene->dirty_tiles[y][end])
                {
                    end++;
                }
                *rectangle = (kct_guition_coconut_rectangle)
                {
                    x * KCT_COCONUT_TILE_WIDTH, y * KCT_COCONUT_TILE_HEIGHT, end * KCT_COCONUT_TILE_WIDTH,
                    (y + 1) * KCT_COCONUT_TILE_HEIGHT
                };

                return true;
            }
        }
    }

    return false;
}

/// @brief Acknowledge only a rectangle that was successfully transmitted.
void kct_guition_coconut_scene_clear_dirty(kct_guition_coconut_scene *scene,
    const kct_guition_coconut_rectangle *rectangle)
{
    for(int y = rectangle->y_start / KCT_COCONUT_TILE_HEIGHT; y < rectangle->y_end / KCT_COCONUT_TILE_HEIGHT; y++)
    {
        for(int x = rectangle->x_start / KCT_COCONUT_TILE_WIDTH; x < rectangle->x_end / KCT_COCONUT_TILE_WIDTH; x++)
        {
            scene->dirty_tiles[y][x] = false;
        }
    }
}

/// @brief Put one pixel into a tightly packed and clipped tile buffer.
static void kct_guition_coconut_pixel(const kct_guition_coconut_rectangle *clip, uint16_t *pixels, int x, int y,
    uint16_t colour)
{
    if(x >= clip->x_start && x < clip->x_end && y >= clip->y_start && y < clip->y_end)
    {
        const size_t width = (size_t)(clip->x_end - clip->x_start);
        pixels[(size_t)(y - clip->y_start) * width + (size_t)(x - clip->x_start)] = colour;
    }
}

/// @brief Fill the intersection of a rectangle and the render tile.
static void kct_guition_coconut_fill(const kct_guition_coconut_rectangle *clip, uint16_t *pixels,
    kct_guition_coconut_rectangle rectangle, uint16_t colour)
{
    const int x_start = rectangle.x_start > clip->x_start ? rectangle.x_start : clip->x_start;
    const int y_start = rectangle.y_start > clip->y_start ? rectangle.y_start : clip->y_start;
    const int x_end = rectangle.x_end < clip->x_end ? rectangle.x_end : clip->x_end;
    const int y_end = rectangle.y_end < clip->y_end ? rectangle.y_end : clip->y_end;
    for(int y = y_start; y < y_end; y++)
    {
        for(int x = x_start; x < x_end; x++)
        {
            kct_guition_coconut_pixel(clip, pixels, x, y, colour);
        }
    }
}

/// @brief Draw a bordered control or counter panel above the play area.
static void kct_guition_coconut_panel(const kct_guition_coconut_rectangle *clip, uint16_t *pixels,
    kct_guition_coconut_rectangle rectangle, uint16_t colour)
{
    kct_guition_coconut_fill(clip, pixels, rectangle, 0xbdf7u);
    rectangle.x_start += 2;
    rectangle.y_start += 2;
    rectangle.x_end -= 2;
    rectangle.y_end -= 2;
    kct_guition_coconut_fill(clip, pixels, rectangle, colour);
}

/// @brief Compact uppercase 5 x 7 font; no external graphics dependencies.
static const uint8_t *kct_guition_coconut_glyph(char character)
{
    static const uint8_t digits[10][7] =
    {
        {14,17,19,21,25,17,14}, {4,12,4,4,4,4,14}, {14,17,1,2,4,8,31},
        {30,1,1,14,1,1,30}, {2,6,10,18,31,2,2}, {31,16,16,30,1,1,30},
        {14,16,16,30,17,17,14}, {31,1,2,4,8,8,8}, {14,17,17,14,17,17,14},
        {14,17,17,15,1,1,14}
    };

    static const uint8_t letters[26][7] =
    {
        {14,17,17,31,17,17,17}, {30,17,17,30,17,17,30}, {14,17,16,16,16,17,14},
        {30,17,17,17,17,17,30}, {31,16,16,30,16,16,31}, {31,16,16,30,16,16,16},
        {14,17,16,23,17,17,15}, {17,17,17,31,17,17,17}, {14,4,4,4,4,4,14},
        {7,2,2,2,2,18,12}, {17,18,20,24,20,18,17}, {16,16,16,16,16,16,31},
        {17,27,21,21,17,17,17}, {17,25,21,19,17,17,17}, {14,17,17,17,17,17,14},
        {30,17,17,30,16,16,16}, {14,17,17,17,21,18,13}, {30,17,17,30,20,18,17},
        {15,16,16,14,1,1,30}, {31,4,4,4,4,4,4}, {17,17,17,17,17,17,14},
        {17,17,17,17,17,10,4}, {17,17,17,21,21,21,10}, {17,17,10,4,10,17,17},
        {17,17,10,4,4,4,4}, {31,1,2,4,8,16,31}
    };

    static const uint8_t blank[7] =
    {
        0
    };

    static const uint8_t colon[7] =
    {
        0,0,4,0,4,0,0
    };

    static const uint8_t percent[7] =
    {
        17,2,4,4,8,16,17
    };

    static const uint8_t bang[7] =
    {
        4,4,4,4,4,0,4
    };

    if(character >= '0' && character <= '9')
    {
        return digits[character - '0'];
    }

    if(character >= 'A' && character <= 'Z')
    {
        return letters[character - 'A'];
    }

    switch(character)
    {
        case ':':
            return colon;
        case '%':
            return percent;
        case '!':
            return bang;
        default:
            return blank;
    }
}

static void kct_guition_coconut_text(const kct_guition_coconut_rectangle *clip, uint16_t *pixels, int x, int y,
    const char *text, int scale, uint16_t colour)
{
    for(size_t index = 0u; text[index] != '\0'; index++, x += 6 * scale)
    {
        const uint8_t *glyph = kct_guition_coconut_glyph(text[index]);
        for(int row = 0; row < 7; row++)
        {
            for(int column = 0; column < 5; column++)
            {
                if((glyph[row] & (1u << (4 - column))) != 0u)
                {
                    const int left = x + column * scale;
                    const int top = y + row * scale;
                    kct_guition_coconut_fill(clip, pixels,
                        (kct_guition_coconut_rectangle){left, top, left + scale, top + scale}, colour);
                }
            }
        }
    }
}

/// @brief Draw a filled circle clipped to the current transfer rectangle.
static void kct_guition_coconut_circle(const kct_guition_coconut_rectangle *clip, uint16_t *pixels, int x, int y,
    int radius, uint16_t colour)
{
    for(int row = -radius; row <= radius; row++)
    {
        for(int column = -radius; column <= radius; column++)
        {
            if(column * column + row * row <= radius * radius)
            {
                kct_guition_coconut_pixel(clip, pixels, x + column, y + row, colour);
            }
        }
    }
}

/// @brief Bresenham line for the aim ray and stall details.
static void kct_guition_coconut_line(const kct_guition_coconut_rectangle *clip, uint16_t *pixels, int x, int y,
    int end_x, int end_y, uint16_t colour)
{
    const int dx = abs(end_x - x);
    const int dy = -abs(end_y - y);
    const int sx = x < end_x ? 1 : -1;
    const int sy = y < end_y ? 1 : -1;
    int error = dx + dy;
    for(;;)
    {
        kct_guition_coconut_pixel(clip, pixels, x, y, colour);
        if(x == end_x && y == end_y)
        {
            break;
        }

        const int twice = 2 * error;
        if(twice >= dy)
        {
            error += dy;
            x += sx;
        }

        if(twice <= dx)
        {
            error += dx;
            y += sy;
        }
    }
}

/// @brief Paint the fairground stall, wooden shelves and striped awning.
static void kct_guition_coconut_stall(const kct_guition_coconut_rectangle *clip, uint16_t *pixels)
{
    kct_guition_coconut_fill(clip, pixels, (kct_guition_coconut_rectangle){0, 0, 480, 272}, 0x52a5u);
    for(int x = 0; x < 480; x += 40)
    {
        kct_guition_coconut_fill(clip, pixels, (kct_guition_coconut_rectangle){x, 34, x + 40, 58},
            (x / 40) % 2 == 0 ? 0xc986u : 0xff99u);
    }

    kct_guition_coconut_fill(clip, pixels, (kct_guition_coconut_rectangle){0, 58, 480, 126}, 0x39a4u);
    kct_guition_coconut_fill(clip, pixels, (kct_guition_coconut_rectangle){0, 114, 480, 126}, 0xa3c6u);
    kct_guition_coconut_fill(clip, pixels, (kct_guition_coconut_rectangle){0, 126, 480, 232}, 0x5b69u);

    for(unsigned int index = 0u; index < KCT_COCONUT_TARGETS; index++)
    {
        const int x = KCT_COCONUT_TARGET_FIRST_X + (int)index * KCT_COCONUT_TARGET_SPACING;
        kct_guition_coconut_fill(clip, pixels, (kct_guition_coconut_rectangle){x - 3, 98, x + 4, 114}, 0xb589u);
        kct_guition_coconut_fill(clip, pixels, (kct_guition_coconut_rectangle){x - 11, 101, x + 12, 105}, 0xd66cu);
    }
}

/// @brief Draw textured brown coconuts, with a downward animation on impact.
static void kct_guition_coconut_targets(const kct_guition_coconut_scene *scene,
    const kct_guition_coconut_rectangle *clip, uint16_t *pixels)
{
    for(unsigned int index = 0u; index < KCT_COCONUT_TARGETS; index++)
    {
        const bool falling = scene->phase == KCT_COCONUT_RESULT && scene->outcome == KCT_COCONUT_HIT &&
            scene->hit_target == (int)index && scene->fall_offset < 36;
        if(scene->knocked_down[index] && !falling)
        {
            continue;
        }

        const int x = falling ? scene->hit_target_x : scene->target_positions[index];
        const int y = KCT_COCONUT_TARGET_Y + (falling ? scene->fall_offset : 0);
        if(x + 15 < clip->x_start || x - 15 >= clip->x_end || y + 15 < clip->y_start || y - 15 >= clip->y_end)
        {
            continue;
        }

        for(int row = -14; row <= 14; row++)
        {
            for(int column = -14; column <= 14; column++)
            {
                if(row * row + column * column > 14 * 14 || (falling && y + row >= 126))
                {
                    continue;
                }

                uint16_t colour = row * row + column * column > 12 * 12 ?
                    0x51e3u :
                    ((column + row + 28) % 5 == 0 ? 0xa4a7u : (column < 0 ? 0xb529u : 0x8ae5u));
                kct_guition_coconut_pixel(clip, pixels, x + column, y + row, colour);
            }
        }

        // Three dark eyes distinguish coconuts from the pale throwing ball.
        if(!falling || y + 7 < 126)
        {
            kct_guition_coconut_circle(clip, pixels, x - 4, y - 4, 2, 0x3102u);
            kct_guition_coconut_circle(clip, pixels, x + 4, y - 4, 2, 0x3102u);
            kct_guition_coconut_circle(clip, pixels, x, y + 3, 2, 0x3102u);
        }
    }
}

/// @brief Draw the player at the throwing position.
static void kct_guition_coconut_thrower(const kct_guition_coconut_rectangle *clip, uint16_t *pixels)
{
    kct_guition_coconut_circle(clip, pixels, 240, 213, 5, 0xf5b0u);
    kct_guition_coconut_fill(clip, pixels, (kct_guition_coconut_rectangle){232, 218, 249, 227}, 0x1d7fu);
    kct_guition_coconut_fill(clip, pixels, (kct_guition_coconut_rectangle){233, 227, 239, 232}, 0x1082u);
    kct_guition_coconut_fill(clip, pixels, (kct_guition_coconut_rectangle){242, 227, 248, 232}, 0x1082u);
    kct_guition_coconut_line(clip, pixels, 232, 220, 226, 226, 0xf5b0u);
    kct_guition_coconut_line(clip, pixels, 248, 220, 254, 226, 0xf5b0u);
}

/// @brief Draw a shaded throwing ball with a bright highlight.
static void kct_guition_coconut_ball(const kct_guition_coconut_scene *scene, const kct_guition_coconut_rectangle *clip,
    uint16_t *pixels)
{
    kct_guition_coconut_circle(clip, pixels, scene->ball_x, scene->ball_y, 6, 0x2945u);
    kct_guition_coconut_circle(clip, pixels, scene->ball_x, scene->ball_y, 5, 0xbdf7u);
    kct_guition_coconut_circle(clip, pixels, scene->ball_x - 2, scene->ball_y - 2, 2, 0xffffu);
}

/// @brief Show the upper semicircle and the current free-flow aim direction.
static void kct_guition_coconut_aim(const kct_guition_coconut_scene *scene, const kct_guition_coconut_rectangle *clip,
    uint16_t *pixels)
{
    if(scene->phase != KCT_COCONUT_READY && scene->phase != KCT_COCONUT_CHARGING)
    {
        return;
    }

    for(int y = -53; y <= 0; y++)
    {
        for(int x = -53; x <= 53; x++)
        {
            const int distance = x * x + y * y;
            if(distance >= 50 * 50 && distance <= 53 * 53)
            {
                kct_guition_coconut_pixel(clip, pixels, KCT_COCONUT_BALL_X + x, KCT_COCONUT_BALL_Y + y, 0xffffu);
            }
        }
    }
    kct_guition_coconut_line(clip, pixels, KCT_COCONUT_BALL_X, KCT_COCONUT_BALL_Y, KCT_COCONUT_BALL_X + scene->aim_x,
        KCT_COCONUT_BALL_Y + scene->aim_y, 0xffe0u);
    kct_guition_coconut_circle(clip, pixels, KCT_COCONUT_BALL_X + scene->aim_x, KCT_COCONUT_BALL_Y + scene->aim_y, 4,
        0xffe0u);
}

/// @brief Show score, remaining balls, individual attempts and rendering FPS.
static void kct_guition_coconut_score(const kct_guition_coconut_scene *scene, const kct_guition_coconut_rectangle *clip,
    uint16_t *pixels)
{
    kct_guition_coconut_fill(clip, pixels, score_rectangle, 0x18e3u);
    char text[32];
    snprintf(text, sizeof(text), "HITS:%u", scene->score);
    kct_guition_coconut_text(clip, pixels, 8, 5, text, 2, 0xffffu);
    snprintf(text, sizeof(text), "BALLS:%u", KCT_COCONUT_SHOTS - scene->attempts);
    kct_guition_coconut_text(clip, pixels, 120, 5, text, 2, 0xffffu);

    for(unsigned int index = 0u; index < KCT_COCONUT_SHOTS; index++)
    {
        const uint16_t colour = scene->shots[index] == KCT_COCONUT_PENDING ?
            0xffffu :
            (scene->shots[index] == KCT_COCONUT_HIT ? 0x07e0u : 0xf800u);
        kct_guition_coconut_circle(clip, pixels, 128 + (int)index * 17, 26, 4, colour);
    }

    kct_guition_coconut_text(clip, pixels, 260, 10, "COCONUT SHY", 1, 0xffe0u);
    kct_guition_coconut_panel(clip, pixels, fps_rectangle, 0x18e3u);
    snprintf(text, sizeof(text), "FPS:%u",
        (unsigned int)(scene->frames_per_second > 999u ? 999u : scene->frames_per_second));
    kct_guition_coconut_text(clip, pixels, 386, 10, text, 2, 0xffffu);
}

/// @brief Display throw outcome or final score, including a perfect round.
static void kct_guition_coconut_message(const kct_guition_coconut_scene *scene,
    const kct_guition_coconut_rectangle *clip, uint16_t *pixels)
{
    char final[24];
    const char *message = NULL;
    if(scene->phase == KCT_COCONUT_FINISHED)
    {
        snprintf(final, sizeof(final), "FINAL: %u OF 3", scene->score);
        message = scene->score == KCT_COCONUT_SHOTS ? "PERFECT: 3 OF 3!" : final;
    }
    else if(scene->phase == KCT_COCONUT_RESULT)
    {
        switch(scene->outcome)
        {
            case KCT_COCONUT_HIT:
                message = "COCONUT DOWN!";
                break;
            case KCT_COCONUT_WEAK:
                message = "TOO WEAK!";
                break;
            case KCT_COCONUT_MISS:
                message = "MISSED!";
                break;
            case KCT_COCONUT_SHORT:
                message = "TOO SHORT!";
                break;
            default:
                break;
        }
    }

    if(message != NULL)
    {
        kct_guition_coconut_panel(clip, pixels, message_rectangle, 0x18e3u);
        kct_guition_coconut_text(clip, pixels, 240 - (int)strlen(message) * 6, 132, message, 2, 0xffffu);
    }
}

/// @brief Force bar and hold-to-throw touch control.
static void kct_guition_coconut_controls(const kct_guition_coconut_scene *scene,
    const kct_guition_coconut_rectangle *clip, uint16_t *pixels)
{
    kct_guition_coconut_fill(clip, pixels, control_rectangle, 0x18e3u);
    char power_text[20];
    snprintf(power_text, sizeof(power_text), "FORCE %u%%", scene->power);
    kct_guition_coconut_text(clip, pixels, 8, 235, power_text, 2, 0xffffu);
    kct_guition_coconut_panel(clip, pixels, (kct_guition_coconut_rectangle){8, 252, 184, 267}, 0x4208u);
    const int fill_width = (int)(scene->power * 172u / 100u);
    kct_guition_coconut_fill(clip, pixels, (kct_guition_coconut_rectangle){10, 254, 10 + fill_width, 265},
        scene->power >= 75u ? 0x07e0u : (scene->power >= 45u ? 0xffe0u : 0xf800u));
    const char *hint = "FREE AIM THEN HOLD";
    const char *button = "THROW";
    uint16_t colour = 0x294du;

    switch(scene->phase)
    {
        case KCT_COCONUT_CHARGING:
            hint = "RELEASE TO THROW";
            button = "RELEASE";
            colour = 0x9460u;
            break;
        case KCT_COCONUT_FLIGHT:
            hint = "BALL IN FLIGHT";
            colour = 0x4208u;
            break;
        case KCT_COCONUT_RESULT:
            hint = "NEXT BALL";
            colour = 0x4208u;
            break;
        case KCT_COCONUT_FINISHED:
            hint = "ROUND COMPLETE";
            button = "RESTART";
            break;
        default:
            break;
    }

    kct_guition_coconut_text(clip, pixels, 190, 244, hint, 1, 0xffffu);
    kct_guition_coconut_panel(clip, pixels, throw_rectangle, colour);
    kct_guition_coconut_text(clip, pixels, 415 - (int)strlen(button) * 6, 245, button, 2, 0xffffu);
}

/// @brief Restore the stall and composite the whole scene into a clipped RGB565 tile.
bool kct_guition_coconut_scene_render(const kct_guition_coconut_scene *scene,
    const kct_guition_coconut_rectangle *rectangle, uint16_t *pixels, size_t pixel_capacity)
{
    if(scene == NULL || rectangle == NULL || pixels == NULL || rectangle->x_start < 0 || rectangle->y_start < 0 ||
        rectangle->x_end > KCT_COCONUT_WIDTH || rectangle->y_end > KCT_COCONUT_HEIGHT ||
        rectangle->x_start >= rectangle->x_end || rectangle->y_start >= rectangle->y_end)
    {
        return false;
    }

    const size_t width = (size_t)(rectangle->x_end - rectangle->x_start);
    const size_t height = (size_t)(rectangle->y_end - rectangle->y_start);
    if(width * height > pixel_capacity)
    {
        return false;
    }

    kct_guition_coconut_stall(rectangle, pixels);
    if(rectangle->y_start < 126 && rectangle->y_end > 75)
    {
        kct_guition_coconut_targets(scene, rectangle, pixels);
    }

    if(rectangle->y_start < 204 && rectangle->y_end > 142)
    {
        kct_guition_coconut_aim(scene, rectangle, pixels);
    }

    if(rectangle->y_start < 232 && rectangle->y_end > 208)
    {
        kct_guition_coconut_thrower(rectangle, pixels);
    }

    if(rectangle->y_start <= scene->ball_y + 8 && rectangle->y_end > scene->ball_y - 8)
    {
        kct_guition_coconut_ball(scene, rectangle, pixels);
    }

    if(rectangle->y_start < 34)
    {
        kct_guition_coconut_score(scene, rectangle, pixels);
    }

    if(rectangle->y_start < 153 && rectangle->y_end > 126)
    {
        kct_guition_coconut_message(scene, rectangle, pixels);
    }

    if(rectangle->y_end > 232)
    {
        kct_guition_coconut_controls(scene, rectangle, pixels);
    }

    return true;
}

// End of file.
