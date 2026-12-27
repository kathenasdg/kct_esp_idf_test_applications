///
/// @file kct_guition_slalom_scene.c
///
/// @brief Run four timed slalom courses and draw the skier, flags and controls.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kct_guition_slalom_scene.h"

typedef kct_guition_slalom_scene game;
typedef kct_guition_slalom_rectangle rect;

static const unsigned limits[] = {5000, 10000, 15000, 30000};
// Leave more time between flags on the first two courses.
static const unsigned gap_min[] = {180, 148, 86, 64};
static const unsigned gap_max[] = {180, 172, 122, 100};
static const unsigned slope_speed[] = {160, 165, 180, 190};

static int clamp(int value, int low, int high)
{
    return value < low ? low : (value > high ? high : value);
}

static rect box(int x, int y, int w, int h)
{
    return (rect){x, y, x + w, y + h};
}

static void mark(game *s, rect r)
{
    int x0 = clamp(r.x_start, 0, KCT_SLALOM_WIDTH);
    int x1 = clamp(r.x_end, 0, KCT_SLALOM_WIDTH);
    int y0 = clamp(r.y_start, 0, KCT_SLALOM_HEIGHT);
    int y1 = clamp(r.y_end, 0, KCT_SLALOM_HEIGHT);
    if(x0 >= x1 || y0 >= y1)
    {
        return;
    }
    for(int y = y0 / 16; y <= (y1 - 1) / 16; ++y)
    {
        for(int x = x0 / 32; x <= (x1 - 1) / 32; ++x)
        {
            s->dirty_tiles[y][x] = true;
        }
    }
}

static void mark_all(game *s)
{
    mark(s, box(0, 0, 480, 272));
}

static void mark_hud(game *s)
{
    mark(s, box(0, 0, 480, 32));
}

static void mark_slider(game *s)
{
    mark(s, box(0, KCT_SLALOM_CONTROL_Y, 480, 40));
}

static uint32_t random_next(game *s)
{
    uint32_t n = s->random_state;
    n ^= n << 13;
    n ^= n >> 17;
    n ^= n << 5;
    return s->random_state = n;
}

static void queue_sound(game *s, kct_guition_slalom_sound sound)
{
    if(s->audio_available && !s->muted && sound > s->pending_sound)
    {
        s->pending_sound = sound;
    }
}

void kct_guition_slalom_scene_set_audio_available(game *s, bool available)
{
    s->audio_available = available;
    if(!available)
    {
        s->pending_sound = KCT_SLALOM_SOUND_NONE;
    }
    mark_hud(s);
}

kct_guition_slalom_sound kct_guition_slalom_scene_take_sound(game *s)
{
    kct_guition_slalom_sound sound = s->pending_sound;
    s->pending_sound = KCT_SLALOM_SOUND_NONE;
    return s->muted || !s->audio_available ? KCT_SLALOM_SOUND_NONE : sound;
}

static void prepare_level(game *s, unsigned level)
{
    s->level = level;
    s->flag_count = 20u << (level - 1);
    s->limit_ticks = limits[level - 1];
    s->next_flag = s->clean = s->missed = s->falls = 0;
    s->elapsed_ticks = s->course_ticks = s->fall_ticks = s->remainder_us = 0;
    s->turn_cooldown = s->cheer_cooldown = 0;
    s->skier_x_milli = 240000;
    s->slider = 0;
    s->slider_active = false;
    s->pending_sound = KCT_SLALOM_SOUND_NONE;
    unsigned crossing = 250;
    for(unsigned i = 0; i < s->flag_count; ++i)
    {
        const int side = i % 2 == 0 ? 1 : -1;
        // Later courses vary both the distance between flags and their position.
        const int spread = level == 1 ? 0 : (int)(level * 7u);
        const int jitter = spread ? (int)(random_next(s) % (unsigned)(2 * spread + 1)) - spread : 0;
        s->flags[i] = (kct_guition_slalom_flag)
        {
            (uint16_t)crossing, (int16_t)(240 - side * (level == 1 ? 8 : 3) + jitter), (int8_t)side
        };
        crossing += gap_min[level - 1] + random_next(s) % (gap_max[level - 1] - gap_min[level - 1] + 1u);
    }
    s->finish_tick = s->flags[s->flag_count - 1].crossing_tick + KCT_SLALOM_FINISH_GAP_TICKS;
    mark_all(s);
}

void kct_guition_slalom_scene_initialize(game *s)
{
    memset(s, 0, sizeof(*s));
    s->random_state = 0x814c2fabu;
    prepare_level(s, 1);
    s->phase = KCT_SLALOM_READY;
}

void kct_guition_slalom_scene_touch_report(game *s, const kct_guition_slalom_contact *contacts, size_t count)
{
    if(!contacts)
    {
        count = 0;
    }
    if(count > KCT_SLALOM_MAX_CONTACTS)
    {
        count = KCT_SLALOM_MAX_CONTACTS;
    }
    bool mute = false, playfield = false;
    const kct_guition_slalom_contact *slider = NULL;
    for(size_t i = 0; i < count; ++i)
    {
        const kct_guition_slalom_contact *p = &contacts[i];
        if(p->x >= KCT_SLALOM_MUTE_X && p->x < 480 && p->y < 32)
        {
            mute = true;
        }
        if(p->y >= 32 && p->y < KCT_SLALOM_CONTROL_Y && p->x < 480)
        {
            playfield = true;
        }
        if(s->slider_active && p->id == s->slider_id)
        {
            slider = p;
        }
    }
    if(mute && !s->mute_down && s->audio_available)
    {
        s->muted = !s->muted;
        s->pending_sound = KCT_SLALOM_SOUND_NONE;
        mark_hud(s);
    }
    s->mute_down = mute;
    if(playfield && !s->contact_down && s->phase != KCT_SLALOM_PLAYING)
    {
        unsigned level =
            s->phase == KCT_SLALOM_LEVEL_COMPLETE ? s->level + 1 : (s->phase == KCT_SLALOM_FINISHED ? 1 : s->level);
        prepare_level(s, level);
        s->phase = KCT_SLALOM_PLAYING;
        slider = NULL;
    }
    // Capture the slider only on a fresh touch, and keep its contact until release.
    if(!s->slider_active && !s->contact_down && s->phase == KCT_SLALOM_PLAYING)
    {
        for(size_t i = 0; i < count; ++i)
        {
            if(contacts[i].y >= KCT_SLALOM_CONTROL_Y && contacts[i].y < 272 &&
                contacts[i].x >= KCT_SLALOM_SLIDER_LEFT - 16 && contacts[i].x <= KCT_SLALOM_SLIDER_RIGHT + 16)
            {
                slider = &contacts[i];
                s->slider_id = slider->id;
                break;
            }
        }
    }
    int position = 0;
    s->slider_active = slider != NULL && s->phase == KCT_SLALOM_PLAYING;
    if(s->slider_active)
    {
        position = clamp((int)slider->x - KCT_SLALOM_SLIDER_CENTRE, -128, 128);
        if(abs(position) <= 5)
        {
            position = 0;
        }
    }
    if(position != s->slider)
    {
        s->slider = position;
        mark_slider(s);
        mark(s, box(s->skier_x_milli / 1000 - 24, KCT_SLALOM_SKIER_Y - 28, 48, 56));
    }
    s->contact_down = count != 0;
}

static int flag_y(const game *s, unsigned index)
{
    return KCT_SLALOM_SKIER_Y +
        ((int)s->flags[index].crossing_tick - (int)s->course_ticks) * (int)slope_speed[s->level - 1] /
        KCT_SLALOM_TICKS_PER_SECOND;
}

static int finish_y(const game *s)
{
    const int distance = ((int)s->finish_tick - (int)s->course_ticks) * (int)slope_speed[s->level - 1];
    // Keep the line below the skier until the crossing tick.
    return KCT_SLALOM_SKIER_Y +
        (distance > 0 ? distance + KCT_SLALOM_TICKS_PER_SECOND - 1 : distance) / KCT_SLALOM_TICKS_PER_SECOND;
}

static void mark_finish(game *s)
{
    const int y = finish_y(s);
    // Only redraw the part of the finish line visible on the slope.
    const int top = clamp(y - 24, 32, KCT_SLALOM_CONTROL_Y);
    const int bottom = clamp(y + 8, 32, KCT_SLALOM_CONTROL_Y);
    mark(s, box(32, top, 416, bottom - top));
}

static rect skier_rect(const game *s)
{
    return box(s->skier_x_milli / 1000 - 25, KCT_SLALOM_SKIER_Y - 28, 50, 56);
}

static void mark_flags(game *s)
{
    for(unsigned i = s->next_flag; i < s->flag_count; ++i)
    {
        int y = flag_y(s, i);
        if(y >= KCT_SLALOM_CONTROL_Y + 24)
        {
            break;
        }
        mark(s, box(s->flags[i].x - 28, y - 24, 56, 32));
    }
}

static unsigned maximum_errors(const game *s)
{
    // Reaching 20 percent fails the level, so allow strictly fewer errors.
    return (s->flag_count * KCT_SLALOM_ERROR_PERCENT - 1u) / 100u;
}

static void end_level(game *s, kct_guition_slalom_phase phase)
{
    s->phase = phase;
    s->slider = 0;
    s->slider_active = false;
    if(phase == KCT_SLALOM_LEVEL_COMPLETE || phase == KCT_SLALOM_FINISHED)
    {
        queue_sound(s, KCT_SLALOM_SOUND_FINISH);
    }
    mark_all(s);
}

static void step(game *s)
{
    if(s->phase != KCT_SLALOM_PLAYING)
    {
        return;
    }
    if(++s->elapsed_ticks % KCT_SLALOM_TICKS_PER_SECOND == 0)
    {
        mark_hud(s);
    }
    if(s->turn_cooldown)
    {
        --s->turn_cooldown;
    }
    if(s->cheer_cooldown)
    {
        --s->cheer_cooldown;
    }
    if(s->fall_ticks)
    {
        // A fall pauses the course, but the race clock keeps running.
        if(--s->fall_ticks == 0)
        {
            mark(s, skier_rect(s));
        }
    }
    else
    {
        const rect previous = skier_rect(s);
        // At full deflection the skier moves at 600 pixels per second.
        const int distance = s->slider * KCT_SLALOM_STEER_PIXELS_PER_SECOND * (KCT_SLALOM_STEP_US / 1000) / 128;
        s->skier_x_milli = clamp(s->skier_x_milli + distance, 38000, 442000);
        if(previous.x_start != skier_rect(s).x_start)
        {
            mark(s, previous);
            mark(s, skier_rect(s));
        }
        if(s->slider && !s->turn_cooldown)
        {
            queue_sound(s, KCT_SLALOM_SOUND_TURN);
            s->turn_cooldown = 32;
        }
        mark_flags(s);
        mark_finish(s);
        ++s->course_ticks;
        while(s->next_flag < s->flag_count && s->flags[s->next_flag].crossing_tick <= s->course_ticks)
        {
            const kct_guition_slalom_flag *f = &s->flags[s->next_flag++];
            const int distance = s->skier_x_milli / 1000 - f->x;
            if(abs(distance) <= 14)
            {
                ++s->falls;
                s->fall_ticks = KCT_SLALOM_FALL_TICKS;
                mark(s, skier_rect(s));
                queue_sound(s, KCT_SLALOM_SOUND_FALL);
            }
            else if(distance * f->side > 0)
            {
                ++s->clean;
                if(!s->cheer_cooldown && s->clean % 5 == 0)
                {
                    queue_sound(s, KCT_SLALOM_SOUND_CHEER);
                    s->cheer_cooldown = 600;
                }
            }
            else
            {
                ++s->missed;
            }
            mark_hud(s);
        }
        mark_flags(s);
        mark_finish(s);
    }
    // Complete the course only when the skier crosses the finish line.
    if(s->course_ticks >= s->finish_tick && !s->fall_ticks)
    {
        // A flag is counted as either clear, missed or hit, never twice.
        if(s->missed + s->falls > maximum_errors(s))
        {
            end_level(s, KCT_SLALOM_TOO_MANY_ERRORS);
        }
        else
        {
            end_level(s, s->level == KCT_SLALOM_LEVELS ? KCT_SLALOM_FINISHED : KCT_SLALOM_LEVEL_COMPLETE);
        }
    }
    else if(s->elapsed_ticks >= s->limit_ticks)
    {
        end_level(s, KCT_SLALOM_TIME_UP);
    }
}

void kct_guition_slalom_scene_advance(game *s, uint64_t elapsed_us)
{
    if(s->phase != KCT_SLALOM_PLAYING)
    {
        return;
    }
    // Bound the work by the longest race, without losing time on a delayed frame.
    uint64_t maximum = (uint64_t)s->limit_ticks * KCT_SLALOM_STEP_US;
    if(elapsed_us > maximum)
    {
        elapsed_us = maximum;
    }
    uint64_t total = elapsed_us + s->remainder_us;
    while(total >= KCT_SLALOM_STEP_US && s->phase == KCT_SLALOM_PLAYING)
    {
        total -= KCT_SLALOM_STEP_US;
        step(s);
    }
    s->remainder_us = s->phase == KCT_SLALOM_PLAYING ? (uint32_t)total : 0;
}

/// @brief Copy the latest scene and hand its dirty tiles to the renderer.
void kct_guition_slalom_scene_snapshot(game *scene, game *snapshot)
{
    *snapshot = *scene;
    memset(scene->dirty_tiles, 0, sizeof(scene->dirty_tiles));
}

bool kct_guition_slalom_scene_next_dirty(const kct_guition_slalom_scene *scene, kct_guition_slalom_rectangle *rectangle)
{
    for(int y = 0; y < KCT_SLALOM_TILE_ROWS; ++y)
    {
        for(int x = 0; x < KCT_SLALOM_TILE_COLUMNS; ++x)
        {
            if(!scene->dirty_tiles[y][x])
            {
                continue;
            }
            int end = x + 1;
            while(end < KCT_SLALOM_TILE_COLUMNS && scene->dirty_tiles[y][end])
            {
                ++end;
            }
            *rectangle = (kct_guition_slalom_rectangle)
            {
                x * KCT_SLALOM_TILE_WIDTH, y * KCT_SLALOM_TILE_HEIGHT, end * KCT_SLALOM_TILE_WIDTH,
                (y + 1) * KCT_SLALOM_TILE_HEIGHT
            };
            return true;
        }
    }
    return false;
}

static bool valid_rectangle(const kct_guition_slalom_rectangle *r)
{
    return r && r->x_start >= 0 && r->y_start >= 0 && r->x_end <= KCT_SLALOM_WIDTH && r->y_end <= KCT_SLALOM_HEIGHT &&
        r->x_start < r->x_end && r->y_start < r->y_end;
}

void kct_guition_slalom_scene_clear_dirty(kct_guition_slalom_scene *scene, const kct_guition_slalom_rectangle *r)
{
    if(!valid_rectangle(r) || r->x_start % KCT_SLALOM_TILE_WIDTH || r->x_end % KCT_SLALOM_TILE_WIDTH ||
        r->y_start % KCT_SLALOM_TILE_HEIGHT || r->y_end % KCT_SLALOM_TILE_HEIGHT)
    {
        return;
    }
    for(int y = r->y_start / KCT_SLALOM_TILE_HEIGHT; y < r->y_end / KCT_SLALOM_TILE_HEIGHT; ++y)
    {
        for(int x = r->x_start / KCT_SLALOM_TILE_WIDTH; x < r->x_end / KCT_SLALOM_TILE_WIDTH; ++x)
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
    const kct_guition_slalom_rectangle *clip;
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

static void draw_rect(const canvas *c, kct_guition_slalom_rectangle r, uint16_t colour)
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

static void tree(const canvas *c, int x, int y)
{
    fill(c, x - 2, y + 18, 4, 10, 0x72e5);
    for(int i = 0; i < 20; ++i)
    {
        int width = 3 + i;
        fill(c, x - width / 2, y + i, width, 1, 0x238b);
    }
    fill(c, x - 5, y + 7, 11, 2, 0xffff);
    fill(c, x - 8, y + 14, 17, 2, 0xffff);
}

static void draw_flag(const canvas *c, const kct_guition_slalom_flag *f, int y)
{
    const int x = f->x;
    const uint16_t colour = f->side > 0 ? 0xe144 : 0x245f;
    fill(c, x - 5, y - 1, 11, 3, 0xad99);
    fill(c, x - 1, y - 21, 3, 22, 0x3188);
    fill(c, x + 2, y - 21, 13, 10, colour);
    fill(c, x + 3, y - 20, 11, 2, 0xffff);
    // The small arrow shows which side of the pole to pass.
    const int ax = x + f->side * 18;
    fill(c, ax - 4, y - 3, 9, 3, colour);
    for(int i = 0; i < 6; ++i)
    {
        fill(c, ax + f->side * i, y - 7 + i, 2, 1, colour);
        fill(c, ax + f->side * i, y + 3 - i, 2, 1, colour);
    }
}

static void draw_finish(const canvas *c, int y)
{
    if(y - 24 >= KCT_SLALOM_CONTROL_Y || y + 8 <= 32)
    {
        return;
    }
    // A chequered line spans the slope, with a sign visible above it.
    for(int x = 32; x < 448; x += 8)
    {
        const uint16_t colour = ((x - 32) / 8) % 2 == 0 ? 0x0000 : 0xffff;
        fill(c, x, y - 8, 8, 8, colour);
        fill(c, x, y, 8, 8, colour == 0x0000 ? 0xffff : 0x0000);
    }
    fill(c, 32, y - 24, 4, 32, 0x194a);
    fill(c, 444, y - 24, 4, 32, 0x194a);
    fill(c, 188, y - 24, 104, 16, 0x194a);
    centred(c, 240, y - 20, 1, "FINISH", 0xffff);
}

static void draw_skier(const canvas *c, const game *s)
{
    int x = s->skier_x_milli / 1000;
    const int y = KCT_SLALOM_SKIER_Y;
    const uint16_t navy = 0x194a, red = 0xe986, yellow = 0xff20;
    if(s->fall_ticks)
    {
        fill(c, x - 21, y + 5, 42, 4, 0xb59a);
        fill(c, x - 17, y - 3, 11, 10, navy);
        fill(c, x - 6, y - 4, 18, 11, red);
        fill(c, x + 12, y - 5, 8, 9, yellow);
        fill(c, x - 23, y + 12, 32, 3, 0x245f);
        fill(c, x - 8, y + 17, 30, 3, 0x245f);
        centred(c, x, y - 21, 1, "FALL", 0xb104);
        return;
    }
    const int lean = s->slider / 32;
    fill(c, x - 10, y + 13, 20, 5, 0xbdba);
    for(int i = -13; i < 19; ++i)
    {
        const int shift = lean * i / 13;
        fill(c, x - 8 + shift, y + i, 3, 1, 0x245f);
        fill(c, x + 5 + shift, y + i, 3, 1, 0x245f);
    }
    fill(c, x - 8 + lean, y - 7, 16, 14, red);
    fill(c, x - 5 + lean, y - 15, 10, 9, yellow);
    fill(c, x - 5 + lean, y - 11, 10, 3, navy);
    fill(c, x - 7, y + 6, 5, 7, navy);
    fill(c, x + 2, y + 6, 5, 7, navy);
    fill(c, x - 13 + lean, y - 5, 5, 7, red);
    fill(c, x + 8 + lean, y - 5, 5, 7, red);
    fill(c, x - 15 + lean, y - 3, 2, 17, navy);
    fill(c, x + 13 + lean, y - 3, 2, 17, navy);
}

bool kct_guition_slalom_scene_render(const game *s, const rect *r, uint16_t *pixels, size_t capacity)
{
    if(!s || !valid_rectangle(r) || !pixels)
    {
        return false;
    }
    const size_t width = (size_t)(r->x_end - r->x_start);
    const size_t height = (size_t)(r->y_end - r->y_start);
    if(capacity < width * height)
    {
        return false;
    }
    const canvas c = {r, pixels, width};
    const uint16_t navy = 0x194a, white = 0xffff, blue = 0x245f;
    draw_rect(&c, *r, 0xefbf);
    // The white slope is bordered by shaded snow and fir trees.
    fill(&c, 0, 32, 32, 200, 0xcf1e);
    fill(&c, 448, 32, 32, 200, 0xcf1e);
    fill(&c, 31, 32, 2, 200, 0xa69d);
    fill(&c, 447, 32, 2, 200, 0xa69d);
    for(int y = 44; y < 232; y += 44)
    {
        tree(&c, 15, y);
        tree(&c, 465, y + 10);
    }
    for(int y = 55; y < 232; y += 38)
    {
        fill(&c, 72, y, 13, 2, 0xdeff);
        fill(&c, 395, y + 12, 13, 2, 0xdeff);
    }
    for(unsigned i = s->next_flag; i < s->flag_count; ++i)
    {
        int y = flag_y(s, i);
        if(y >= KCT_SLALOM_CONTROL_Y + 24)
        {
            break;
        }
        draw_flag(&c, &s->flags[i], y);
    }
    draw_finish(&c, finish_y(s));
    draw_skier(&c, s);

    // Draw the two fixed control areas last to clip course objects at their edges.
    fill(&c, 0, 0, 480, 32, navy);
    char message[64];
    snprintf(message, sizeof(message), "LEVEL %u OF 4", s->level);
    text(&c, 7, 4, 1, message, white);
    unsigned seconds =
        (s->limit_ticks - s->elapsed_ticks + KCT_SLALOM_TICKS_PER_SECOND - 1u) / KCT_SLALOM_TICKS_PER_SECOND;
    snprintf(message, sizeof(message), "TIME %03u", seconds);
    text(&c, 7, 16, 1, message, seconds <= 5 ? 0xff20 : white);
    snprintf(message, sizeof(message), "FLAGS %03u OF %03u", s->next_flag, s->flag_count);
    text(&c, 122, 4, 1, message, white);
    snprintf(message, sizeof(message), "ERRORS %03u MAX %03u", s->missed + s->falls, maximum_errors(s));
    text(&c, 236, 4, 1, message, s->missed + s->falls > maximum_errors(s) ? 0xff20 : white);
    snprintf(message, sizeof(message), "CLEAR %03u  MISS %03u  FALL %03u", s->clean, s->missed, s->falls);
    text(&c, 122, 16, 1, message, white);
    fill(&c, 392, 3, 84, 26, 0x7d9b);
    fill(&c, 394, 5, 80, 22, navy);
    centred(&c, 434, 12, 1, !s->audio_available ? "NO AUDIO" : (s->muted ? "UNMUTE" : "MUTE"), white);
    fill(&c, 0, 232, 480, 40, navy);
    centred(&c, 240, 235, 1, "SLIDE TO STEER", white);
    fill(&c, 112, 252, 257, 5, 0x8dba);
    fill(&c, 239, 247, 3, 15, white);
    fill(&c, 240 + s->slider - 10, 246, 21, 20, blue);
    fill(&c, 240 + s->slider - 8, 248, 17, 16, white);
    text(&c, 65, 250, 1, "LEFT", white);
    text(&c, 388, 250, 1, "RIGHT", white);

    if(s->phase != KCT_SLALOM_PLAYING)
    {
        fill(&c, 90, 104, 300, 92, 0x7d9b);
        fill(&c, 93, 107, 294, 86, navy);
        const char *heading = "SLALOM";
        const char *prompt = "TAP TO START";
        if(s->phase == KCT_SLALOM_LEVEL_COMPLETE)
        {
            heading = "LEVEL COMPLETE";
            prompt = "TAP FOR NEXT LEVEL";
        }
        else if(s->phase == KCT_SLALOM_TIME_UP)
        {
            heading = "TIME UP";
            prompt = "TAP TO RETRY LEVEL";
        }
        else if(s->phase == KCT_SLALOM_TOO_MANY_ERRORS)
        {
            heading = "TOO MANY ERRORS";
            prompt = "TAP TO RETRY LEVEL";
        }
        else if(s->phase == KCT_SLALOM_FINISHED)
        {
            heading = "ALL LEVELS DONE";
            prompt = "TAP TO PLAY AGAIN";
        }
        centred(&c, 240, 116, 2, heading, white);
        if(s->phase == KCT_SLALOM_READY)
        {
            centred(&c, 240, 140, 1, "FOLLOW THE FLAG ARROWS", white);
            centred(&c, 240, 151, 1, "RELEASE SLIDER TO GO STRAIGHT", white);
            snprintf(message, sizeof(message), "ALLOW FEWER THAN %u PERCENT ERRORS",
                (unsigned)KCT_SLALOM_ERROR_PERCENT);
            centred(&c, 240, 162, 1, message, white);
        }
        else
        {
            snprintf(message, sizeof(message), "CLEAR %u  MISS %u  FALL %u", s->clean, s->missed, s->falls);
            centred(&c, 240, 151, 1, message, white);
            if(s->phase == KCT_SLALOM_TOO_MANY_ERRORS)
            {
                snprintf(message, sizeof(message), "ERRORS %u  MAXIMUM ALLOWED %u", s->missed + s->falls,
                    maximum_errors(s));
                centred(&c, 240, 162, 1, message, 0xff20);
            }
        }
        centred(&c, 240, 176, 1, prompt, 0xff20);
    }
    return true;
}

// End of file.
