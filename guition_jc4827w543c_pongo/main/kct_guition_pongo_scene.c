///
/// @file kct_guition_pongo_scene.c
///
/// @brief Manage Pongo gameplay, ball movement, paddle collisions, scoring and screen rendering.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include "kct_guition_pongo_scene.h"

#include <math.h>
#include <string.h>

#define STEP_US 5000u
#define MAX_ELAPSED_US 100000u
#define SERVE_US 800000u
#define CENTRE_Y ((KCT_PONGO_COURT_TOP + KCT_PONGO_COURT_BOTTOM) / 2.0f)
#define HALF_PADDLE (KCT_PONGO_PADDLE_HEIGHT / 2.0f)
#define BALL_MIN_Y (KCT_PONGO_COURT_TOP + KCT_PONGO_BALL_RADIUS)
#define BALL_MAX_Y (KCT_PONGO_COURT_BOTTOM - KCT_PONGO_BALL_RADIUS)

_Static_assert(KCT_PONGO_WIN_SCORE >= 1 && KCT_PONGO_WIN_SCORE <= 9,
    "The scoreboard supports single-digit scores only.");

static float clamp(float value, float low, float high)
{
    return fminf(high, fmaxf(low, value));
}

static int rounded(float value)
{
    return (int)lroundf(value);
}

static float move_towards(float current, float target, float maximum_step)
{
    return current + clamp(target - current, -maximum_step, maximum_step);
}

static kct_guition_pongo_rectangle paddle_rect(int x, float y)
{
    int top = rounded(y) - KCT_PONGO_PADDLE_HEIGHT / 2;

    return (kct_guition_pongo_rectangle){x, top, x + KCT_PONGO_PADDLE_WIDTH, top + KCT_PONGO_PADDLE_HEIGHT};
}

static kct_guition_pongo_rectangle ball_rect(const kct_guition_pongo_scene *scene)
{
    int x = rounded(scene->ball_x), y = rounded(scene->ball_y);

    return (kct_guition_pongo_rectangle)
    {
        x - KCT_PONGO_BALL_RADIUS, y - KCT_PONGO_BALL_RADIUS, x + KCT_PONGO_BALL_RADIUS, y + KCT_PONGO_BALL_RADIUS
    };
}

static void mark(kct_guition_pongo_scene *scene, kct_guition_pongo_rectangle rectangle)
{
    int x0 = rectangle.x_start < 0 ? 0 : rectangle.x_start;
    int y0 = rectangle.y_start < 0 ? 0 : rectangle.y_start;
    int x1 = rectangle.x_end > KCT_PONGO_WIDTH ? KCT_PONGO_WIDTH : rectangle.x_end;
    int y1 = rectangle.y_end > KCT_PONGO_HEIGHT ? KCT_PONGO_HEIGHT : rectangle.y_end;

    if(x0 >= x1 || y0 >= y1)
    {
        return;
    }

    for(int y = y0 / KCT_PONGO_TILE_HEIGHT; y <= (y1 - 1) / KCT_PONGO_TILE_HEIGHT; ++y)
    {
        for(int x = x0 / KCT_PONGO_TILE_WIDTH; x <= (x1 - 1) / KCT_PONGO_TILE_WIDTH; ++x)
        {
            scene->dirty_tiles[y][x] = true;
        }
    }
}

static void mark_movement(kct_guition_pongo_scene *scene, kct_guition_pongo_rectangle old,
    kct_guition_pongo_rectangle current)
{
    if(old.x_start != current.x_start || old.y_start != current.y_start || old.x_end != current.x_end ||
        old.y_end != current.y_end)
    {
        mark(scene, old);
        mark(scene, current);
    }
}

static void centre_ball(kct_guition_pongo_scene *scene)
{
    scene->ball_x = KCT_PONGO_WIDTH / 2.0f;
    scene->ball_y = CENTRE_Y;
    scene->vx = 0.0f;
    scene->vy = 0.0f;
}

static void prepare_serve(kct_guition_pongo_scene *scene, int direction)
{
    centre_ball(scene);
    scene->serve_direction = direction;
    scene->serve_us = SERVE_US;
    scene->phase = KCT_PONGO_SERVE;
}

void kct_guition_pongo_scene_initialize(kct_guition_pongo_scene *scene)
{
    memset(scene, 0, sizeof(*scene));
    scene->player_y = scene->cpu_y = scene->target_y = CENTRE_Y;
    centre_ball(scene);
    scene->phase = KCT_PONGO_READY;
    scene->audio_available = true;
    mark(scene, (kct_guition_pongo_rectangle){0, 0, KCT_PONGO_WIDTH, KCT_PONGO_HEIGHT});
}

static kct_guition_pongo_rectangle mute_rect(void)
{
    return (kct_guition_pongo_rectangle)
    {
        KCT_PONGO_MUTE_X, KCT_PONGO_MUTE_Y, KCT_PONGO_MUTE_X + KCT_PONGO_MUTE_WIDTH,
        KCT_PONGO_MUTE_Y + KCT_PONGO_MUTE_HEIGHT
    };
}

void kct_guition_pongo_scene_set_audio_available(kct_guition_pongo_scene *scene, bool available)
{
    scene->audio_available = available;
    if(!available)
    {
        scene->pending_sound = KCT_PONGO_SOUND_NONE;
    }

    mark(scene, mute_rect());
}

static void queue_sound(kct_guition_pongo_scene *scene, kct_guition_pongo_sound sound)
{
    // Keep the most important sound if several events occur in one frame.
    if(scene->audio_available && !scene->muted && sound > scene->pending_sound)
    {
        scene->pending_sound = sound;
    }
}

kct_guition_pongo_sound kct_guition_pongo_scene_take_sound(kct_guition_pongo_scene *scene)
{
    const kct_guition_pongo_sound sound = scene->pending_sound;
    scene->pending_sound = KCT_PONGO_SOUND_NONE;

    return scene->muted || !scene->audio_available ? KCT_PONGO_SOUND_NONE : sound;
}

void kct_guition_pongo_scene_touch(kct_guition_pongo_scene *scene, bool pressed, uint16_t x_position,
    uint16_t y_position)
{
    if(!pressed)
    {
        scene->touch_pressed = false;
        scene->mute_touch = false;
        return;
    }

    const kct_guition_pongo_rectangle button = mute_rect();
    if(!scene->touch_pressed && x_position >= button.x_start && x_position < button.x_end &&
        y_position >= button.y_start && y_position < button.y_end)
    {
        scene->touch_pressed = true;
        scene->mute_touch = true;
        if(scene->audio_available)
        {
            scene->muted = !scene->muted;
            scene->pending_sound = KCT_PONGO_SOUND_NONE;
            mark(scene, button);
        }

        return;
    }

    // A finger that started on the sound button cannot also move the paddle.
    if(scene->mute_touch)
    {
        return;
    }

    if(!scene->touch_pressed && (scene->phase == KCT_PONGO_READY || scene->phase == KCT_PONGO_FINISHED))
    {
        const bool muted = scene->muted, available = scene->audio_available;
        kct_guition_pongo_scene_initialize(scene);
        scene->muted = muted;
        scene->audio_available = available;
        prepare_serve(scene, -1);
    }

    scene->touch_pressed = true;
    if(y_position < KCT_PONGO_HEIGHT)
    {
        scene->target_y =
            clamp((float)y_position, KCT_PONGO_COURT_TOP + HALF_PADDLE, KCT_PONGO_COURT_BOTTOM - HALF_PADDLE);
    }
}

static void score_point(kct_guition_pongo_scene *scene, bool player_won)
{
    if(player_won)
    {
        ++scene->player_score;
    }
    else
    {
        ++scene->cpu_score;
    }
    ++scene->rally;

    if(scene->player_score == KCT_PONGO_WIN_SCORE || scene->cpu_score == KCT_PONGO_WIN_SCORE)
    {
        centre_ball(scene);
        scene->phase = KCT_PONGO_FINISHED;
        queue_sound(scene, player_won ? KCT_PONGO_SOUND_WIN : KCT_PONGO_SOUND_LOSS);
    }
    else
    {
        queue_sound(scene, KCT_PONGO_SOUND_SCORE);
        // Serve towards the player who conceded the point.
        prepare_serve(scene, player_won ? 1 : -1);
    }
}

static void bounce_paddle(kct_guition_pongo_scene *scene, float paddle_y, int direction)
{
    const float offset = clamp((scene->ball_y - paddle_y) / HALF_PADDLE, -1.0f, 1.0f);
    const float speed = fminf(380.0f, fabsf(scene->vx) + 12.0f);
    scene->vx = speed * (float)direction;
    scene->vy = offset * 220.0f;
    queue_sound(scene, KCT_PONGO_SOUND_PADDLE);
}

static void step(kct_guition_pongo_scene *scene)
{
    const float dt = STEP_US / 1000000.0f;
    if(scene->phase != KCT_PONGO_SERVE && scene->phase != KCT_PONGO_PLAYING)
    {
        return;
    }

    scene->player_y = move_towards(scene->player_y, scene->target_y, 480.0f * dt);
    // The opponent is slower than the player and does not track a ball moving away.
    float cpu_target = scene->vx > 0.0f ? scene->ball_y : CENTRE_Y;
    cpu_target = clamp(cpu_target, KCT_PONGO_COURT_TOP + HALF_PADDLE, KCT_PONGO_COURT_BOTTOM - HALF_PADDLE);
    if(fabsf(cpu_target - scene->cpu_y) > 5.0f)
    {
        scene->cpu_y = move_towards(scene->cpu_y, cpu_target, 145.0f * dt);
    }

    if(scene->phase == KCT_PONGO_SERVE)
    {
        if(scene->serve_us > STEP_US)
        {
            scene->serve_us -= STEP_US;
        }
        else
        {
            scene->serve_us = 0;
            scene->vx = 190.0f * (float)scene->serve_direction;
            scene->vy = (scene->rally % 2u == 0u) ? 95.0f : -95.0f;
            scene->phase = KCT_PONGO_PLAYING;
        }

        return;
    }

    const float old_x = scene->ball_x;
    scene->ball_x += scene->vx * dt;
    scene->ball_y += scene->vy * dt;

    if(scene->ball_y < BALL_MIN_Y)
    {
        scene->ball_y = 2.0f * BALL_MIN_Y - scene->ball_y;
        scene->vy = fabsf(scene->vy);
        queue_sound(scene, KCT_PONGO_SOUND_WALL);
    }
    else if(scene->ball_y > BALL_MAX_Y)
    {
        scene->ball_y = 2.0f * BALL_MAX_Y - scene->ball_y;
        scene->vy = -fabsf(scene->vy);
        queue_sound(scene, KCT_PONGO_SOUND_WALL);
    }

    const float left_face = KCT_PONGO_LEFT_X + KCT_PONGO_PADDLE_WIDTH + KCT_PONGO_BALL_RADIUS;
    const float right_face = KCT_PONGO_RIGHT_X - KCT_PONGO_BALL_RADIUS;
    // Check crossings of the front faces only, so a missed ball cannot bounce off the back.
    // A 5 ms step limits ball movement to less than two pixels horizontally.
    if(scene->vx < 0.0f && old_x >= left_face && scene->ball_x <= left_face &&
        fabsf(scene->ball_y - scene->player_y) <= HALF_PADDLE + KCT_PONGO_BALL_RADIUS)
    {
        scene->ball_x = 2.0f * left_face - scene->ball_x;
        bounce_paddle(scene, scene->player_y, 1);
    }
    else if(scene->vx > 0.0f && old_x <= right_face && scene->ball_x >= right_face &&
        fabsf(scene->ball_y - scene->cpu_y) <= HALF_PADDLE + KCT_PONGO_BALL_RADIUS)
    {
        scene->ball_x = 2.0f * right_face - scene->ball_x;
        bounce_paddle(scene, scene->cpu_y, -1);
    }

    if(scene->ball_x + KCT_PONGO_BALL_RADIUS <= 0.0f)
    {
        score_point(scene, false);
    }
    else if(scene->ball_x - KCT_PONGO_BALL_RADIUS >= KCT_PONGO_WIDTH)
    {
        score_point(scene, true);
    }
}

void kct_guition_pongo_scene_advance(kct_guition_pongo_scene *scene, uint64_t elapsed_us)
{
    kct_guition_pongo_rectangle old_player = paddle_rect(KCT_PONGO_LEFT_X, scene->player_y);
    kct_guition_pongo_rectangle old_cpu = paddle_rect(KCT_PONGO_RIGHT_X, scene->cpu_y);
    kct_guition_pongo_rectangle old_ball = ball_rect(scene);
    kct_guition_pongo_phase old_phase = scene->phase;
    unsigned old_score = scene->player_score + scene->cpu_score;
    // Do not replay a long backlog after a stalled display transfer.
    if(elapsed_us > MAX_ELAPSED_US)
    {
        elapsed_us = MAX_ELAPSED_US;
    }

    scene->remainder_us += (uint32_t)elapsed_us;
    while(scene->remainder_us >= STEP_US)
    {
        scene->remainder_us -= STEP_US;
        step(scene);
    }

    mark_movement(scene, old_player, paddle_rect(KCT_PONGO_LEFT_X, scene->player_y));
    mark_movement(scene, old_cpu, paddle_rect(KCT_PONGO_RIGHT_X, scene->cpu_y));
    mark_movement(scene, old_ball, ball_rect(scene));
    if(old_score != scene->player_score + scene->cpu_score)
    {
        mark(scene, (kct_guition_pongo_rectangle){0, 0, KCT_PONGO_WIDTH, KCT_PONGO_COURT_TOP});
    }

    if(old_phase != scene->phase)
    {
        mark(scene, (kct_guition_pongo_rectangle){88, 108, 392, 192});
    }
}

bool kct_guition_pongo_scene_next_dirty(const kct_guition_pongo_scene *scene, kct_guition_pongo_rectangle *rectangle)
{
    for(int y = 0; y < KCT_PONGO_TILE_ROWS; ++y)
    {
        for(int x = 0; x < KCT_PONGO_TILE_COLUMNS; ++x)
        {
            if(!scene->dirty_tiles[y][x])
            {
                continue;
            }

            int end = x + 1;
            while(end < KCT_PONGO_TILE_COLUMNS && scene->dirty_tiles[y][end])
            {
                ++end;
            }
            *rectangle = (kct_guition_pongo_rectangle)
            {
                x * KCT_PONGO_TILE_WIDTH, y * KCT_PONGO_TILE_HEIGHT, end * KCT_PONGO_TILE_WIDTH,
                (y + 1) * KCT_PONGO_TILE_HEIGHT
            };

            return true;
        }
    }
    return false;
}

static bool valid_rectangle(const kct_guition_pongo_rectangle *r)
{
    return r && r->x_start >= 0 && r->y_start >= 0 && r->x_end <= KCT_PONGO_WIDTH && r->y_end <= KCT_PONGO_HEIGHT &&
        r->x_start < r->x_end && r->y_start < r->y_end;
}

void kct_guition_pongo_scene_clear_dirty(kct_guition_pongo_scene *scene, const kct_guition_pongo_rectangle *r)
{
    if(!valid_rectangle(r) || r->x_start % KCT_PONGO_TILE_WIDTH || r->x_end % KCT_PONGO_TILE_WIDTH ||
        r->y_start % KCT_PONGO_TILE_HEIGHT || r->y_end % KCT_PONGO_TILE_HEIGHT)
    {
        return;
    }

    for(int y = r->y_start / KCT_PONGO_TILE_HEIGHT; y < r->y_end / KCT_PONGO_TILE_HEIGHT; ++y)
    {
        for(int x = r->x_start / KCT_PONGO_TILE_WIDTH; x < r->x_end / KCT_PONGO_TILE_WIDTH; ++x)
        {
            scene->dirty_tiles[y][x] = false;
        }
    }
}

// A small bitmap alphabet keeps the renderer independent of a font library.
static const uint8_t glyphs[36][7] =
{
    {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},
    {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
    {14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},
    {14,17,17,15,1,1,14},
    {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},
    {30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
    {14,17,16,23,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},
    {7,2,2,2,2,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
    {17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},
    {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
    {15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},
    {17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},
    {17,17,10,4,4,4,4},{31,1,2,4,8,16,31}
};

typedef struct
{
    const kct_guition_pongo_rectangle *clip;
    uint16_t *pixels;
    size_t stride;
} canvas;

static void fill(const canvas *c, int x, int y, int w, int h, uint16_t colour)
{
    int x0 = x > c->clip->x_start ? x : c->clip->x_start;
    int y0 = y > c->clip->y_start ? y : c->clip->y_start;
    int x1 = x + w < c->clip->x_end ? x + w : c->clip->x_end;
    int y1 = y + h < c->clip->y_end ? y + h : c->clip->y_end;
    if(x0 >= x1 || y0 >= y1)
    {
        return;
    }

    for(int row = y0; row < y1; ++row)
    {
        uint16_t *out = c->pixels + (size_t)(row - c->clip->y_start) * c->stride + (size_t)(x0 - c->clip->x_start);
        for(int col = x0; col < x1; ++col)
        {
            *out++ = colour;
        }
    }
}

static void draw_rect(const canvas *c, kct_guition_pongo_rectangle r, uint16_t colour)
{
    fill(c, r.x_start, r.y_start, r.x_end - r.x_start, r.y_end - r.y_start, colour);
}

static void text(const canvas *c, int x, int y, int scale, const char *s, uint16_t colour)
{
    for(; *s; ++s, x += 6 * scale)
    {
        int index = *s >= '0' && *s <= '9' ? *s - '0' : (*s >= 'A' && *s <= 'Z' ? *s - 'A' + 10 : -1);
        if(index < 0)
        {
            continue;
        }

        for(int row = 0; row < 7; ++row)
        {
            for(int col = 0; col < 5; ++col)
            {
                if(glyphs[index][row] & (1u << (4 - col)))
                {
                    fill(c, x + col * scale, y + row * scale, scale, scale, colour);
                }
            }
        }
    }
}

static void centred(const canvas *c, int centre, int y, int scale, const char *s, uint16_t colour)
{
    text(c, centre - ((int)strlen(s) * 6 - 1) * scale / 2, y, scale, s, colour);
}

bool kct_guition_pongo_scene_render(const kct_guition_pongo_scene *scene, const kct_guition_pongo_rectangle *r,
    uint16_t *pixels, size_t capacity)
{
    if(!scene || !pixels || !valid_rectangle(r))
    {
        return false;
    }

    size_t stride = (size_t)(r->x_end - r->x_start);
    if(capacity < stride * (size_t)(r->y_end - r->y_start))
    {
        return false;
    }

    const canvas c = {r, pixels, stride};
    const uint16_t white = 0xffffu, grey = 0x7befu, black = 0x0000u;
    fill(&c, r->x_start, r->y_start, r->x_end - r->x_start, r->y_end - r->y_start, black);
    fill(&c, 0, KCT_PONGO_COURT_TOP - 2, KCT_PONGO_WIDTH, 2, white);
    fill(&c, 0, KCT_PONGO_COURT_BOTTOM, KCT_PONGO_WIDTH, 2, white);

    for(int y = KCT_PONGO_COURT_TOP + 5; y < KCT_PONGO_COURT_BOTTOM - 6; y += 16)
    {
        fill(&c, KCT_PONGO_WIDTH / 2 - 1, y, 2, 8, grey);
    }

    char player[] = {(char)('0' + scene->player_score), '\0'};
    char cpu[] = {(char)('0' + scene->cpu_score), '\0'};
    text(&c, 12, 12, 2, "YOU", grey);
    text(&c, 414, 12, 2, "CPU", grey);
    centred(&c, 165, 5, 4, player, white);
    centred(&c, 315, 5, 4, cpu, white);
    centred(&c, 240, 12, 2, "PONGO", white);
    draw_rect(&c, mute_rect(), grey);
    fill(&c, KCT_PONGO_MUTE_X + 1, KCT_PONGO_MUTE_Y + 1, KCT_PONGO_MUTE_WIDTH - 2, KCT_PONGO_MUTE_HEIGHT - 2, black);
    const int mute_centre = KCT_PONGO_MUTE_X + KCT_PONGO_MUTE_WIDTH / 2;
    if(!scene->audio_available)
    {
        centred(&c, mute_centre, 15, 1, "NO AUDIO", grey);
    }
    else if(scene->muted)
    {
        centred(&c, mute_centre, 15, 1, "UNMUTE", white);
    }
    else
    {
        centred(&c, mute_centre, 12, 2, "MUTE", white);
    }

    draw_rect(&c, paddle_rect(KCT_PONGO_LEFT_X, scene->player_y), white);
    draw_rect(&c, paddle_rect(KCT_PONGO_RIGHT_X, scene->cpu_y), white);
    draw_rect(&c, ball_rect(scene), white);
    if(scene->phase != KCT_PONGO_PLAYING)
    {
        fill(&c, 88, 108, 304, 84, grey);
        fill(&c, 90, 110, 300, 80, black);
        const char *heading = scene->phase == KCT_PONGO_READY ?
            "PONGO" :
            (scene->phase == KCT_PONGO_SERVE ? "GET READY" :
                                               (scene->player_score == KCT_PONGO_WIN_SCORE ? "YOU WIN" : "CPU WINS"));
        centred(&c, 240, 119, 3, heading, white);
        centred(&c, 240, 151, 2,
            scene->phase == KCT_PONGO_READY ? "TAP TO START" :
                                              (scene->phase == KCT_PONGO_SERVE ? "DRAG TO MOVE" : "TAP TO REPLAY"),
            white);
        char target[] = "FIRST TO 0";
        target[sizeof(target) - 2] = (char)('0' + KCT_PONGO_WIN_SCORE);
        centred(&c, 240, 173, 1, target, grey);
    }

    return true;
}

// End of file.
