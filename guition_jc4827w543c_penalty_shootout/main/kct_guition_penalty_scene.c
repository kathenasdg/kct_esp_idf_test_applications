///
/// @file kct_guition_penalty_scene.c
///
/// @brief Penalty shootout mechanics and incremental RGB565 rendering.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kct_guition_penalty_scene.h"

static const kct_guition_penalty_rectangle fps_rectangle = {378, 0, 480, 34};
static const kct_guition_penalty_rectangle score_rectangle = {0, 0, 378, 34};
static const kct_guition_penalty_rectangle control_rectangle = {0, 232, 480, 272};
static const kct_guition_penalty_rectangle shoot_rectangle = {354, 234, 476, 268};
static const kct_guition_penalty_rectangle aim_rectangle = {183, 142, 298, 204};
static const kct_guition_penalty_rectangle message_rectangle = {106, 94, 374, 121};
static const uint64_t result_duration_microseconds = 1200000u;
static const uint64_t charge_rise_microseconds = 1000000u;

// Original 33 x 33 pixel-art football. A dot is transparent.
static const char football_sprite[33][33 + 1] =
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
static void kct_guition_penalty_mark(kct_guition_penalty_scene *scene, kct_guition_penalty_rectangle rectangle)
{
    if(rectangle.x_start < 0)
    {
        rectangle.x_start = 0;
    }
    if(rectangle.y_start < 0)
    {
        rectangle.y_start = 0;
    }
    if(rectangle.x_end > KCT_PENALTY_WIDTH)
    {
        rectangle.x_end = KCT_PENALTY_WIDTH;
    }
    if(rectangle.y_end > KCT_PENALTY_HEIGHT)
    {
        rectangle.y_end = KCT_PENALTY_HEIGHT;
    }
    if(rectangle.x_start >= rectangle.x_end || rectangle.y_start >= rectangle.y_end)
    {
        return;
    }

    for(int y = rectangle.y_start / KCT_PENALTY_TILE_HEIGHT; y <= (rectangle.y_end - 1) / KCT_PENALTY_TILE_HEIGHT; y++)
    {
        for(int x = rectangle.x_start / KCT_PENALTY_TILE_WIDTH; x <= (rectangle.x_end - 1) / KCT_PENALTY_TILE_WIDTH;
            x++)
        {
            scene->dirty_tiles[y][x] = true;
        }
    }
}

/// @brief Clamp a coordinate or velocity-derived displacement.
static int kct_guition_penalty_clamp(int value, int minimum, int maximum)
{
    return value < minimum ? minimum : (value > maximum ? maximum : value);
}

/// @brief Mark old and new object locations for background restoration.
static void kct_guition_penalty_mark_ball(kct_guition_penalty_scene *scene)
{
    kct_guition_penalty_mark(scene,
        (kct_guition_penalty_rectangle){scene->ball_x - 9, scene->ball_y - 9, scene->ball_x + 10, scene->ball_y + 10});
}

static void kct_guition_penalty_mark_keeper(kct_guition_penalty_scene *scene)
{
    kct_guition_penalty_mark(scene,
        (kct_guition_penalty_rectangle){scene->keeper_x - 34, 43, scene->keeper_x + 35, 88});
}

static void kct_guition_penalty_move_ball(kct_guition_penalty_scene *scene, int x, int y)
{
    if(x != scene->ball_x || y != scene->ball_y)
    {
        kct_guition_penalty_mark_ball(scene);
        scene->ball_x = x;
        scene->ball_y = y;
        kct_guition_penalty_mark_ball(scene);
    }
}

static void kct_guition_penalty_move_keeper(kct_guition_penalty_scene *scene, int x)
{
    if(x != scene->keeper_x)
    {
        kct_guition_penalty_mark_keeper(scene);
        scene->keeper_x = x;
        kct_guition_penalty_mark_keeper(scene);
    }
}

/// @brief Prepare a fresh penalty without changing scores or contact ownership.
static void kct_guition_penalty_prepare(kct_guition_penalty_scene *scene, uint64_t now)
{
    kct_guition_penalty_mark(scene, aim_rectangle);
    kct_guition_penalty_mark(scene, (kct_guition_penalty_rectangle){225, 208, 256, 232});
    kct_guition_penalty_mark(scene, message_rectangle);
    kct_guition_penalty_mark(scene, score_rectangle);
    kct_guition_penalty_mark(scene, control_rectangle);
    kct_guition_penalty_move_ball(scene, KCT_PENALTY_BALL_X, KCT_PENALTY_BALL_Y);
    scene->phase = KCT_PENALTY_READY;
    scene->outcome = KCT_PENALTY_PENDING;
    scene->power = 0u;
    scene->aim_x = 0;
    scene->aim_y = -KCT_PENALTY_AIM_RADIUS;
    scene->ready_microseconds = now;
    scene->phase_microseconds = now;
    scene->aim_drag = false;
    kct_guition_penalty_move_keeper(scene, 240);
}

void kct_guition_penalty_scene_initialize(kct_guition_penalty_scene *scene, uint64_t now)
{
    memset(scene, 0, sizeof(*scene));
    scene->now_microseconds = now;
    scene->fps_start_microseconds = now;
    kct_guition_penalty_prepare(scene, now);
    kct_guition_penalty_mark(scene, (kct_guition_penalty_rectangle){0, 0, KCT_PENALTY_WIDTH, KCT_PENALTY_HEIGHT});
}

/// @brief Direction is a ray from the ball through a point on the upper semicircle.
static bool kct_guition_penalty_set_aim(kct_guition_penalty_scene *scene, int x, int y)
{
    const int dx = x - KCT_PENALTY_BALL_X;
    const int dy = y - KCT_PENALTY_BALL_Y;
    const int distance_squared = dx * dx + dy * dy;
    if(dy > 0 || distance_squared < 20 * 20 || distance_squared > 66 * 66)
    {
        return false;
    }
    int distance = 1;
    while(distance * distance < distance_squared)
    {
        distance++;
    }
    // Preserve direction and normalise the marker to the visible semicircle.
    const int aim_x = dx * KCT_PENALTY_AIM_RADIUS / distance;
    const int aim_y = dy * KCT_PENALTY_AIM_RADIUS / distance;
    if(aim_x != scene->aim_x || aim_y != scene->aim_y)
    {
        scene->aim_x = aim_x;
        scene->aim_y = aim_y;
        kct_guition_penalty_mark(scene, aim_rectangle);
    }
    return true;
}

/// @brief A triangular 0-100-0 power meter, one second in each direction.
static unsigned int kct_guition_penalty_power(uint64_t elapsed)
{
    const uint64_t cycle = elapsed % (2u * charge_rise_microseconds);
    const uint64_t rise = cycle <= charge_rise_microseconds ? cycle : 2u * charge_rise_microseconds - cycle;
    return (unsigned int)(rise * 100u / charge_rise_microseconds);
}

/// @brief The keeper patrols while waiting, varying the starting position each shot.
static int kct_guition_penalty_patrol(const kct_guition_penalty_scene *scene, uint64_t now)
{
    const unsigned int shot = scene->attempts[0] + scene->attempts[1];
    const uint64_t cycle =
        ((now - scene->ready_microseconds) % 2400000u + 600000u + (uint64_t)shot * 370000u) % 2400000u;
    const uint64_t leg = cycle <= 1200000u ? cycle : 2400000u - cycle;
    return 148 + (int)(leg * 184u / 1200000u);
}

/// @brief Launch in the selected direction; clip wide shots at the edge of the pitch.
static void kct_guition_penalty_shoot(kct_guition_penalty_scene *scene, uint64_t now)
{
    scene->power = kct_guition_penalty_power(now - scene->phase_microseconds);
    const int rise = KCT_PENALTY_BALL_Y - KCT_PENALTY_GOAL_Y;
    const int aim_up = -scene->aim_y;
    int x = KCT_PENALTY_BALL_X;
    int y = KCT_PENALTY_GOAL_Y;
    if(aim_up == 0)
    {
        x = scene->aim_x < 0 ? 10 : 469;
        y = KCT_PENALTY_BALL_Y;
    }
    else
    {
        x += scene->aim_x * rise / aim_up;
        if(x < 10 || x > 469)
        {
            x = kct_guition_penalty_clamp(x, 10, 469);
            y = KCT_PENALTY_BALL_Y - (x - KCT_PENALTY_BALL_X) * aim_up / scene->aim_x;
        }
    }
    if(scene->power < 20u)
    {
        const int percent = 35 + (int)scene->power * 3;
        x = KCT_PENALTY_BALL_X + (x - KCT_PENALTY_BALL_X) * percent / 100;
        y = KCT_PENALTY_BALL_Y + (y - KCT_PENALTY_BALL_Y) * percent / 100;
    }
    scene->target_x = x;
    scene->target_y = y;
    scene->keeper_start_x = scene->keeper_x;
    scene->flight_microseconds = 900000u - (uint64_t)scene->power * 6000u;
    scene->phase_microseconds = now;
    scene->phase = KCT_PENALTY_FLIGHT;
    kct_guition_penalty_mark(scene, aim_rectangle);
    kct_guition_penalty_mark(scene, control_rectangle);
}

/// @brief A strong keeper reacts after 100 ms, then dives at 240 pixels per second.
static int kct_guition_penalty_keeper_at(const kct_guition_penalty_scene *scene, uint64_t elapsed)
{
    const uint64_t reaction_microseconds = 100000u;
    const int destination = kct_guition_penalty_clamp(scene->target_x, 128, 352);
    const int distance = destination - scene->keeper_start_x;
    if(elapsed <= reaction_microseconds)
    {
        return scene->keeper_start_x;
    }
    const int reach = (int)((elapsed - reaction_microseconds) * 240u / 1000000u);
    return scene->keeper_start_x + kct_guition_penalty_clamp(distance, -reach, reach);
}

/// @brief Resolve exactly one attempt, using the keeper position at the crossing time.
static void kct_guition_penalty_resolve(kct_guition_penalty_scene *scene, uint64_t now)
{
    if(scene->power < 20u)
    {
        scene->outcome = KCT_PENALTY_SHORT;
    }
    else if(scene->target_y != KCT_PENALTY_GOAL_Y || scene->target_x < 118 || scene->target_x > 362)
    {
        scene->outcome = KCT_PENALTY_WIDE;
    }
    else if(abs(scene->target_x - scene->keeper_x) <= 35)
    {
        scene->outcome = KCT_PENALTY_SAVED;
    }
    else
    {
        scene->outcome = KCT_PENALTY_GOAL;
        scene->goals[scene->player]++;
    }
    scene->shots[scene->player][scene->attempts[scene->player]++] = scene->outcome;
    scene->phase = KCT_PENALTY_RESULT;
    scene->phase_microseconds = now;
    kct_guition_penalty_mark(scene, score_rectangle);
    kct_guition_penalty_mark(scene, control_rectangle);
    kct_guition_penalty_mark(scene, message_rectangle);
}

/// @brief Advance timers from the monotonic clock, independent of rendering speed.
bool kct_guition_penalty_scene_advance(kct_guition_penalty_scene *scene, uint64_t now)
{
    if(now < scene->now_microseconds)
    {
        return false;
    }
    scene->now_microseconds = now;
    const uint64_t elapsed = now - scene->phase_microseconds;
    switch(scene->phase)
    {
        case KCT_PENALTY_READY:
        case KCT_PENALTY_CHARGING:
            kct_guition_penalty_move_keeper(scene, kct_guition_penalty_patrol(scene, now));
            if(scene->phase == KCT_PENALTY_CHARGING)
            {
                const unsigned int power = kct_guition_penalty_power(elapsed);
                if(power != scene->power)
                {
                    scene->power = power;
                    kct_guition_penalty_mark(scene, control_rectangle);
                }
            }
            break;
        case KCT_PENALTY_FLIGHT:
        {
            const uint64_t flight = elapsed < scene->flight_microseconds ? elapsed : scene->flight_microseconds;
            const int x = KCT_PENALTY_BALL_X +
                (int)((int64_t)(scene->target_x - KCT_PENALTY_BALL_X) * (int64_t)flight /
                    (int64_t)scene->flight_microseconds);
            const int y = KCT_PENALTY_BALL_Y +
                (int)((int64_t)(scene->target_y - KCT_PENALTY_BALL_Y) * (int64_t)flight /
                    (int64_t)scene->flight_microseconds);
            kct_guition_penalty_move_ball(scene, x, y);
            kct_guition_penalty_move_keeper(scene, kct_guition_penalty_keeper_at(scene, flight));
            if(flight == scene->flight_microseconds)
            {
                kct_guition_penalty_resolve(scene, now);
            }
            break;
        }
        case KCT_PENALTY_RESULT:
            if(elapsed >= result_duration_microseconds)
            {
                if(scene->attempts[0] == KCT_PENALTY_SHOTS && scene->attempts[1] == KCT_PENALTY_SHOTS)
                {
                    scene->phase = KCT_PENALTY_FINISHED;
                    kct_guition_penalty_mark(scene, message_rectangle);
                    kct_guition_penalty_mark(scene, control_rectangle);
                    kct_guition_penalty_mark(scene, score_rectangle);
                }
                else
                {
                    scene->player = 1u - scene->player;
                    kct_guition_penalty_prepare(scene, now);
                }
            }
            break;
        case KCT_PENALTY_FINISHED:
            break;
    }
    kct_guition_penalty_rectangle rectangle = {0};
    return kct_guition_penalty_scene_next_dirty(scene, &rectangle);
}

/// @brief Accept one gesture at a time; releasing the shoot button launches the ball.
void kct_guition_penalty_scene_touch(kct_guition_penalty_scene *scene, bool pressed, uint16_t x, uint16_t y,
    uint64_t now)
{
    if(now < scene->now_microseconds)
    {
        return;
    }
    kct_guition_penalty_scene_advance(scene, now);
    if(pressed && !scene->touch_pressed)
    {
        const bool shoot = x >= shoot_rectangle.x_start && x < shoot_rectangle.x_end && y >= shoot_rectangle.y_start &&
            y < shoot_rectangle.y_end;
        if(scene->phase == KCT_PENALTY_FINISHED && shoot)
        {
            kct_guition_penalty_scene_initialize(scene, now);
        }
        else if(scene->phase == KCT_PENALTY_READY)
        {
            if(shoot)
            {
                scene->phase = KCT_PENALTY_CHARGING;
                scene->phase_microseconds = now;
                scene->power = 0u;
                kct_guition_penalty_mark(scene, control_rectangle);
            }
            else if(x < KCT_PENALTY_WIDTH && y < KCT_PENALTY_HEIGHT)
            {
                scene->aim_drag = kct_guition_penalty_set_aim(scene, x, y);
            }
        }
    }
    else if(pressed && scene->aim_drag && scene->phase == KCT_PENALTY_READY && x < KCT_PENALTY_WIDTH &&
        y < KCT_PENALTY_HEIGHT)
    {
        kct_guition_penalty_set_aim(scene, x, y);
    }
    else if(!pressed && scene->touch_pressed)
    {
        if(scene->phase == KCT_PENALTY_CHARGING)
        {
            kct_guition_penalty_shoot(scene, now);
        }
        scene->aim_drag = false;
    }
    scene->touch_pressed = pressed;
}

/// @brief Count a frame only after all of its dirty rectangles were transmitted.
void kct_guition_penalty_scene_frame_completed(kct_guition_penalty_scene *scene)
{
    if(scene->frames_completed < UINT32_MAX)
    {
        scene->frames_completed++;
    }
}

/// @brief Calculate the frame rate using completed frames and elapsed time in microseconds.
bool kct_guition_penalty_scene_update_fps(kct_guition_penalty_scene *scene, uint64_t now_microseconds)
{
    if(now_microseconds < scene->fps_start_microseconds)
    {
        scene->fps_start_microseconds = now_microseconds;
        scene->frames_completed = 0u;
        scene->frames_per_second = 0u;
        kct_guition_penalty_mark(scene, fps_rectangle);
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
        kct_guition_penalty_mark(scene, fps_rectangle);
    }
    scene->frames_completed = 0u;
    scene->fps_start_microseconds = now_microseconds;
    return true;
}

/// @brief Combine adjacent changed tiles into one packed horizontal transfer.
bool kct_guition_penalty_scene_next_dirty(const kct_guition_penalty_scene *scene,
    kct_guition_penalty_rectangle *rectangle)
{
    for(int y = 0; y < KCT_PENALTY_TILE_ROWS; y++)
    {
        for(int x = 0; x < KCT_PENALTY_TILE_COLUMNS; x++)
        {
            if(scene->dirty_tiles[y][x])
            {
                int end = x + 1;
                while(end < KCT_PENALTY_TILE_COLUMNS && scene->dirty_tiles[y][end])
                {
                    end++;
                }
                *rectangle = (kct_guition_penalty_rectangle)
                {
                    x * KCT_PENALTY_TILE_WIDTH, y * KCT_PENALTY_TILE_HEIGHT, end * KCT_PENALTY_TILE_WIDTH,
                    (y + 1) * KCT_PENALTY_TILE_HEIGHT
                };
                return true;
            }
        }
    }
    return false;
}

/// @brief Acknowledge only a rectangle that was successfully transmitted.
void kct_guition_penalty_scene_clear_dirty(kct_guition_penalty_scene *scene,
    const kct_guition_penalty_rectangle *rectangle)
{
    for(int y = rectangle->y_start / KCT_PENALTY_TILE_HEIGHT; y < rectangle->y_end / KCT_PENALTY_TILE_HEIGHT; y++)
    {
        for(int x = rectangle->x_start / KCT_PENALTY_TILE_WIDTH; x < rectangle->x_end / KCT_PENALTY_TILE_WIDTH; x++)
        {
            scene->dirty_tiles[y][x] = false;
        }
    }
}

/// @brief Put one pixel into a tightly packed and clipped tile buffer.
static void kct_guition_penalty_pixel(const kct_guition_penalty_rectangle *clip, uint16_t *pixels, int x, int y,
    uint16_t colour)
{
    if(x >= clip->x_start && x < clip->x_end && y >= clip->y_start && y < clip->y_end)
    {
        const size_t width = (size_t)(clip->x_end - clip->x_start);
        pixels[(size_t)(y - clip->y_start) * width + (size_t)(x - clip->x_start)] = colour;
    }
}

/// @brief Fill the intersection of a rectangle and the render tile.
static void kct_guition_penalty_fill(const kct_guition_penalty_rectangle *clip, uint16_t *pixels,
    kct_guition_penalty_rectangle rectangle, uint16_t colour)
{
    const int x_start = rectangle.x_start > clip->x_start ? rectangle.x_start : clip->x_start;
    const int y_start = rectangle.y_start > clip->y_start ? rectangle.y_start : clip->y_start;
    const int x_end = rectangle.x_end < clip->x_end ? rectangle.x_end : clip->x_end;
    const int y_end = rectangle.y_end < clip->y_end ? rectangle.y_end : clip->y_end;
    for(int y = y_start; y < y_end; y++)
    {
        for(int x = x_start; x < x_end; x++)
        {
            kct_guition_penalty_pixel(clip, pixels, x, y, colour);
        }
    }
}

/// @brief Draw a bordered control or counter panel above the footballs.
static void kct_guition_penalty_panel(const kct_guition_penalty_rectangle *clip, uint16_t *pixels,
    kct_guition_penalty_rectangle rectangle, uint16_t colour)
{
    kct_guition_penalty_fill(clip, pixels, rectangle, 0xbdf7u);
    rectangle.x_start += 2;
    rectangle.y_start += 2;
    rectangle.x_end -= 2;
    rectangle.y_end -= 2;
    kct_guition_penalty_fill(clip, pixels, rectangle, colour);
}

/// @brief Compact uppercase 5 x 7 font; no external graphics dependencies.
static const uint8_t *kct_guition_penalty_glyph(char character)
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
    static const uint8_t blank[7] = {0};
    static const uint8_t colon[7] = {0, 0, 4, 0, 4, 0, 0};
    static const uint8_t percent[7] = {17, 2, 4, 4, 8, 16, 17};
    static const uint8_t bang[7] = {4, 4, 4, 4, 4, 0, 4};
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

static void kct_guition_penalty_text(const kct_guition_penalty_rectangle *clip, uint16_t *pixels, int x, int y,
    const char *text, int scale, uint16_t colour)
{
    for(size_t index = 0u; text[index] != '\0'; index++, x += 6 * scale)
    {
        const uint8_t *glyph = kct_guition_penalty_glyph(text[index]);
        for(int row = 0; row < 7; row++)
        {
            for(int column = 0; column < 5; column++)
            {
                if((glyph[row] & (1u << (4 - column))) != 0u)
                {
                    const int left = x + column * scale;
                    const int top = y + row * scale;
                    kct_guition_penalty_fill(clip, pixels,
                        (kct_guition_penalty_rectangle){left, top, left + scale, top + scale}, colour);
                }
            }
        }
    }
}

/// @brief Draw a filled circle clipped to the current transfer rectangle.
static void kct_guition_penalty_circle(const kct_guition_penalty_rectangle *clip, uint16_t *pixels, int x, int y,
    int radius, uint16_t colour)
{
    for(int row = -radius; row <= radius; row++)
    {
        for(int column = -radius; column <= radius; column++)
        {
            if(column * column + row * row <= radius * radius)
            {
                kct_guition_penalty_pixel(clip, pixels, x + column, y + row, colour);
            }
        }
    }
}

/// @brief Bresenham line for the aim ray and pitch details.
static void kct_guition_penalty_line(const kct_guition_penalty_rectangle *clip, uint16_t *pixels, int x, int y,
    int end_x, int end_y, uint16_t colour)
{
    const int dx = abs(end_x - x);
    const int dy = -abs(end_y - y);
    const int sx = x < end_x ? 1 : -1;
    const int sy = y < end_y ? 1 : -1;
    int error = dx + dy;
    for(;;)
    {
        kct_guition_penalty_pixel(clip, pixels, x, y, colour);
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

/// @brief Fixed pitch with goal net, posts and penalty area.
static void kct_guition_penalty_pitch(const kct_guition_penalty_rectangle *clip, uint16_t *pixels)
{
    const size_t width = (size_t)(clip->x_end - clip->x_start);
    for(int y = clip->y_start; y < clip->y_end; y++)
    {
        for(int x = clip->x_start; x < clip->x_end; x++)
        {
            uint16_t colour = ((x / 48) & 1) == 0 ? 0x13a7u : 0x1386u;
            if(x >= 108 && x <= 372 && y >= 42 && y <= 67)
            {
                colour = ((x - 108) % 16 == 0 || (y - 42) % 8 == 0) ? 0x8410u : 0x2945u;
            }
            pixels[(size_t)(y - clip->y_start) * width + (size_t)(x - clip->x_start)] = colour;
        }
    }
    kct_guition_penalty_fill(clip, pixels, (kct_guition_penalty_rectangle){108, 39, 373, 44}, 0xffffu);
    kct_guition_penalty_fill(clip, pixels, (kct_guition_penalty_rectangle){108, 39, 114, 71}, 0xffffu);
    kct_guition_penalty_fill(clip, pixels, (kct_guition_penalty_rectangle){367, 39, 373, 71}, 0xffffu);
    kct_guition_penalty_line(clip, pixels, 8, 68, 471, 68, 0xbdf7u);
    kct_guition_penalty_line(clip, pixels, 70, 69, 70, 133, 0xbdf7u);
    kct_guition_penalty_line(clip, pixels, 410, 69, 410, 133, 0xbdf7u);
    kct_guition_penalty_line(clip, pixels, 70, 133, 410, 133, 0xbdf7u);
    kct_guition_penalty_circle(clip, pixels, 240, 199, 2, 0xffffu);
}

/// @brief Draw a football player using simple original pixel-art shapes.
static void kct_guition_penalty_shooter(const kct_guition_penalty_scene *scene,
    const kct_guition_penalty_rectangle *clip, uint16_t *pixels)
{
    const uint16_t shirt = scene->player == 0u ? 0x1d7fu : 0xf9c7u;
    kct_guition_penalty_circle(clip, pixels, 240, 213, 5, 0xf5b0u);
    kct_guition_penalty_fill(clip, pixels, (kct_guition_penalty_rectangle){232, 218, 249, 227}, shirt);
    kct_guition_penalty_fill(clip, pixels, (kct_guition_penalty_rectangle){233, 227, 239, 232}, 0x1082u);
    kct_guition_penalty_fill(clip, pixels, (kct_guition_penalty_rectangle){242, 227, 248, 232}, 0x1082u);
    kct_guition_penalty_line(clip, pixels, 232, 220, 226, 226, 0xf5b0u);
    kct_guition_penalty_line(clip, pixels, 248, 220, 254, 226, 0xf5b0u);
}

/// @brief Keeper's gloves and body correspond to the reach used by the save logic.
static void kct_guition_penalty_keeper(const kct_guition_penalty_scene *scene,
    const kct_guition_penalty_rectangle *clip, uint16_t *pixels)
{
    const int x = scene->keeper_x;
    kct_guition_penalty_circle(clip, pixels, x, 50, 6, 0xf5b0u);
    kct_guition_penalty_fill(clip, pixels, (kct_guition_penalty_rectangle){x - 12, 56, x + 13, 73}, 0xfda0u);
    kct_guition_penalty_fill(clip, pixels, (kct_guition_penalty_rectangle){x - 32, 60, x + 33, 65}, 0xfda0u);
    kct_guition_penalty_circle(clip, pixels, x - 29, 62, 5, 0xffffu);
    kct_guition_penalty_circle(clip, pixels, x + 29, 62, 5, 0xffffu);
    kct_guition_penalty_fill(clip, pixels, (kct_guition_penalty_rectangle){x - 11, 73, x - 3, 84}, 0x18e3u);
    kct_guition_penalty_fill(clip, pixels, (kct_guition_penalty_rectangle){x + 4, 73, x + 12, 84}, 0x18e3u);
}

/// @brief Scale the original 33-pixel football down to 17 pixels, preserving transparency.
static void kct_guition_penalty_ball(const kct_guition_penalty_scene *scene, const kct_guition_penalty_rectangle *clip,
    uint16_t *pixels)
{
    for(int y = 0; y < 17; y++)
    {
        for(int x = 0; x < 17; x++)
        {
            const char pixel = football_sprite[y * 2][x * 2];
            if(pixel != '.')
            {
                const uint16_t colour = pixel == 'w' ? 0xffffu : (pixel == 's' ? 0xad75u : 0x1082u);
                kct_guition_penalty_pixel(clip, pixels, scene->ball_x - 8 + x, scene->ball_y - 8 + y, colour);
            }
        }
    }
}

/// @brief Show the upper semicircle, selected point and exact direction ray.
static void kct_guition_penalty_aim(const kct_guition_penalty_scene *scene, const kct_guition_penalty_rectangle *clip,
    uint16_t *pixels)
{
    if(scene->phase != KCT_PENALTY_READY && scene->phase != KCT_PENALTY_CHARGING)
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
                kct_guition_penalty_pixel(clip, pixels, KCT_PENALTY_BALL_X + x, KCT_PENALTY_BALL_Y + y, 0xffffu);
            }
        }
    }
    kct_guition_penalty_line(clip, pixels, KCT_PENALTY_BALL_X, KCT_PENALTY_BALL_Y, KCT_PENALTY_BALL_X + scene->aim_x,
        KCT_PENALTY_BALL_Y + scene->aim_y, 0xffe0u);
    kct_guition_penalty_circle(clip, pixels, KCT_PENALTY_BALL_X + scene->aim_x, KCT_PENALTY_BALL_Y + scene->aim_y, 4,
        0xffe0u);
}

static uint16_t kct_guition_penalty_result_colour(kct_guition_penalty_outcome outcome)
{
    switch(outcome)
    {
        case KCT_PENALTY_GOAL:
            return 0x07e0u;
        case KCT_PENALTY_SAVED:
            return 0xfd20u;
        case KCT_PENALTY_WIDE:
        case KCT_PENALTY_SHORT:
            return 0xf800u;
        default:
            return 0x630cu;
    }
}

/// @brief Scoreboard and five individual attempt indicators for both players.
static void kct_guition_penalty_score(const kct_guition_penalty_scene *scene, const kct_guition_penalty_rectangle *clip,
    uint16_t *pixels)
{
    kct_guition_penalty_fill(clip, pixels, score_rectangle, 0x18e3u);
    for(unsigned int player = 0u; player < KCT_PENALTY_PLAYERS; player++)
    {
        const int x = player == 0u ? 5 : 137;
        char text[12];
        snprintf(text, sizeof(text), "P%u:%u", player + 1u, scene->goals[player]);
        kct_guition_penalty_text(clip, pixels, x, 3, text, 2, 0xffffu);
        for(unsigned int shot = 0u; shot < KCT_PENALTY_SHOTS; shot++)
        {
            kct_guition_penalty_circle(clip, pixels, x + 5 + (int)shot * 13, 25, 4,
                kct_guition_penalty_result_colour(scene->shots[player][shot]));
        }
    }
    char turn[12];
    if(scene->phase == KCT_PENALTY_FINISHED)
    {
        snprintf(turn, sizeof(turn), "FINAL");
    }
    else
    {
        snprintf(turn, sizeof(turn), "P%u TURN", scene->player + 1u);
    }
    kct_guition_penalty_text(clip, pixels, 265, 10, turn, 2, 0xffe0u);
    kct_guition_penalty_panel(clip, pixels, fps_rectangle, 0x18e3u);
    char fps[16];
    snprintf(fps, sizeof(fps), "FPS:%u",
        (unsigned int)(scene->frames_per_second > 999u ? 999u : scene->frames_per_second));
    kct_guition_penalty_text(clip, pixels, 386, 10, fps, 2, 0xffffu);
}

/// @brief Shot result or final match result, with a replay button after ten shots.
static void kct_guition_penalty_message(const kct_guition_penalty_scene *scene,
    const kct_guition_penalty_rectangle *clip, uint16_t *pixels)
{
    const char *message = NULL;
    if(scene->phase == KCT_PENALTY_FINISHED)
    {
        message = scene->goals[0] == scene->goals[1] ?
            "DRAW" :
            (scene->goals[0] > scene->goals[1] ? "PLAYER 1 WINS" : "PLAYER 2 WINS");
    }
    else if(scene->phase == KCT_PENALTY_RESULT)
    {
        switch(scene->outcome)
        {
            case KCT_PENALTY_GOAL:
                message = "GOAL!";
                break;
            case KCT_PENALTY_SAVED:
                message = "SAVED!";
                break;
            case KCT_PENALTY_WIDE:
                message = "WIDE!";
                break;
            case KCT_PENALTY_SHORT:
                message = "TOO SHORT!";
                break;
            default:
                break;
        }
    }
    if(message != NULL)
    {
        kct_guition_penalty_panel(clip, pixels, message_rectangle, 0x18e3u);
        kct_guition_penalty_text(clip, pixels, 240 - (int)strlen(message) * 6, 100, message, 2, 0xffffu);
    }
}

/// @brief Power bar and hold-to-shoot touch control.
static void kct_guition_penalty_controls(const kct_guition_penalty_scene *scene,
    const kct_guition_penalty_rectangle *clip, uint16_t *pixels)
{
    kct_guition_penalty_fill(clip, pixels, control_rectangle, 0x18e3u);
    char power_text[20];
    snprintf(power_text, sizeof(power_text), "POWER %u%%", scene->power);
    kct_guition_penalty_text(clip, pixels, 8, 235, power_text, 2, 0xffffu);
    kct_guition_penalty_panel(clip, pixels, (kct_guition_penalty_rectangle){8, 252, 184, 267}, 0x4208u);
    const int fill_width = (int)(scene->power * 172u / 100u);
    kct_guition_penalty_fill(clip, pixels, (kct_guition_penalty_rectangle){10, 254, 10 + fill_width, 265},
        scene->power >= 80u ? 0x07e0u : (scene->power >= 20u ? 0xffe0u : 0xf800u));
    const char *hint = "AIM THEN HOLD";
    const char *button = "SHOOT";
    uint16_t colour = 0x294du;
    switch(scene->phase)
    {
        case KCT_PENALTY_CHARGING:
            hint = "RELEASE TO KICK";
            button = "RELEASE";
            colour = 0x9460u;
            break;
        case KCT_PENALTY_FLIGHT:
            hint = "SHOT IN FLIGHT";
            colour = 0x4208u;
            break;
        case KCT_PENALTY_RESULT:
            hint = "NEXT PLAYER";
            colour = 0x4208u;
            break;
        case KCT_PENALTY_FINISHED:
            hint = "MATCH COMPLETE";
            button = "RESTART";
            break;
        default:
            break;
    }
    kct_guition_penalty_text(clip, pixels, 190, 244, hint, 1, 0xffffu);
    kct_guition_penalty_panel(clip, pixels, shoot_rectangle, colour);
    kct_guition_penalty_text(clip, pixels, 415 - (int)strlen(button) * 6, 245, button, 2, 0xffffu);
}

/// @brief Restore the pitch and composite the whole scene into a clipped RGB565 tile.
bool kct_guition_penalty_scene_render(const kct_guition_penalty_scene *scene,
    const kct_guition_penalty_rectangle *rectangle, uint16_t *pixels, size_t pixel_capacity)
{
    if(scene == NULL || rectangle == NULL || pixels == NULL || rectangle->x_start < 0 || rectangle->y_start < 0 ||
        rectangle->x_end > KCT_PENALTY_WIDTH || rectangle->y_end > KCT_PENALTY_HEIGHT ||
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
    kct_guition_penalty_pitch(rectangle, pixels);
    if(rectangle->y_start < 88 && rectangle->y_end > 43)
    {
        kct_guition_penalty_keeper(scene, rectangle, pixels);
    }
    if(rectangle->y_start < 204 && rectangle->y_end > 142)
    {
        kct_guition_penalty_aim(scene, rectangle, pixels);
    }
    if(rectangle->y_start < 232 && rectangle->y_end > 208)
    {
        kct_guition_penalty_shooter(scene, rectangle, pixels);
    }
    if(rectangle->y_start <= scene->ball_y + 8 && rectangle->y_end > scene->ball_y - 8)
    {
        kct_guition_penalty_ball(scene, rectangle, pixels);
    }
    if(rectangle->y_start < 34)
    {
        kct_guition_penalty_score(scene, rectangle, pixels);
    }
    if(rectangle->y_start < 121 && rectangle->y_end > 94)
    {
        kct_guition_penalty_message(scene, rectangle, pixels);
    }
    if(rectangle->y_end > 232)
    {
        kct_guition_penalty_controls(scene, rectangle, pixels);
    }
    return true;
}

// End of file.
