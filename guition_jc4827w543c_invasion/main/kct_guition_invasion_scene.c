///
/// @file kct_guition_invasion_scene.c
///
/// @brief Manage Invasion gameplay, movement, collisions, scoring and screen rendering.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include "kct_guition_invasion_scene.h"

#include <stdio.h>
#include <string.h>

#define STEP_US 10000u
#define MAX_ELAPSED_US 100000u
#define FIRE_TICKS 22u
#define SHIELD_TICKS 100u
#define WAVE_TICKS 120u
#define SAUCER_TICKS 1500u
#define MAX_SCORE 999999u
#define SHOT_WIDTH 3
#define SHOT_HEIGHT 8
#define SAUCER_WIDTH 28
#define SAUCER_HEIGHT 10
#define SAUCER_Y 36
#define SAUCER_STEP_PIXELS 1

typedef kct_guition_invasion_scene game;
typedef kct_guition_invasion_rectangle rect;
typedef kct_guition_invasion_shot shot;

static rect box(int x, int y, int w, int h)
{
    return (rect){x, y, x + w, y + h};
}

static bool overlaps(rect a, rect b)
{
    return a.x_start < b.x_end && a.x_end > b.x_start && a.y_start < b.y_end && a.y_end > b.y_start;
}

static int clamp(int n, int lo, int hi)
{
    return n < lo ? lo : (n > hi ? hi : n);
}

static rect alien_rect(const game *s, int row, int col)
{
    return box(s->formation_x + col * KCT_INVASION_ALIEN_X_SPACING, s->formation_y + row * KCT_INVASION_ALIEN_Y_SPACING,
        KCT_INVASION_ALIEN_WIDTH, KCT_INVASION_ALIEN_HEIGHT);
}

static rect ship_rect(const game *s)
{
    return box(s->ship_x - KCT_INVASION_SHIP_WIDTH / 2, KCT_INVASION_SHIP_Y, KCT_INVASION_SHIP_WIDTH,
        KCT_INVASION_SHIP_HEIGHT);
}

static rect shot_rect(const shot *p)
{
    return box(p->x, p->y, SHOT_WIDTH, SHOT_HEIGHT);
}

static rect saucer_rect(const game *s)
{
    return box(s->saucer_x, SAUCER_Y, SAUCER_WIDTH, SAUCER_HEIGHT);
}

static rect shield_rect(int shield, int row, int col)
{
    return box(50 + shield * 110 + col * KCT_INVASION_SHIELD_CELL,
        KCT_INVASION_SHIELD_Y + row * KCT_INVASION_SHIELD_CELL, KCT_INVASION_SHIELD_CELL, KCT_INVASION_SHIELD_CELL);
}

static rect mute_rect(void)
{
    return box(KCT_INVASION_MUTE_X, KCT_INVASION_MUTE_Y, KCT_INVASION_MUTE_WIDTH, KCT_INVASION_MUTE_HEIGHT);
}

static rect fire_rect(void)
{
    return box(KCT_INVASION_FIRE_X, KCT_INVASION_FIRE_Y, KCT_INVASION_FIRE_WIDTH, KCT_INVASION_FIRE_HEIGHT);
}

static rect fire_guard_rect(void)
{
    // Ignore movement touches near FIRE, without enlarging the button itself.
    const int margin = KCT_INVASION_FIRE_GUARD_PIXELS;
    return box(KCT_INVASION_FIRE_X - margin, KCT_INVASION_FIRE_Y - margin, KCT_INVASION_FIRE_WIDTH + 2 * margin,
        KCT_INVASION_FIRE_HEIGHT + 2 * margin);
}

static rect move_rect(bool right)
{
    return box(right ? KCT_INVASION_RIGHT_X : KCT_INVASION_LEFT_X, KCT_INVASION_MOVE_Y, KCT_INVASION_MOVE_WIDTH,
        KCT_INVASION_MOVE_HEIGHT);
}

static rect move_guard_rect(void)
{
    const int margin = KCT_INVASION_MOVE_GUARD_PIXELS;
    return box(KCT_INVASION_LEFT_X - margin, KCT_INVASION_MOVE_Y - margin,
        KCT_INVASION_RIGHT_X + KCT_INVASION_MOVE_WIDTH - KCT_INVASION_LEFT_X + 2 * margin,
        KCT_INVASION_MOVE_HEIGHT + 2 * margin);
}

static void mark(kct_guition_invasion_scene *scene, kct_guition_invasion_rectangle rectangle)
{
    int x0 = rectangle.x_start < 0 ? 0 : rectangle.x_start;
    int y0 = rectangle.y_start < 0 ? 0 : rectangle.y_start;
    int x1 = rectangle.x_end > KCT_INVASION_WIDTH ? KCT_INVASION_WIDTH : rectangle.x_end;
    int y1 = rectangle.y_end > KCT_INVASION_HEIGHT ? KCT_INVASION_HEIGHT : rectangle.y_end;
    if(x0 >= x1 || y0 >= y1)
        return;
    for(int y = y0 / KCT_INVASION_TILE_HEIGHT; y <= (y1 - 1) / KCT_INVASION_TILE_HEIGHT; ++y)
        for(int x = x0 / KCT_INVASION_TILE_WIDTH; x <= (x1 - 1) / KCT_INVASION_TILE_WIDTH; ++x)
            scene->dirty_tiles[y][x] = true;
}

static void mark_movement(kct_guition_invasion_scene *scene, kct_guition_invasion_rectangle old,
    kct_guition_invasion_rectangle current)
{
    if(old.x_start != current.x_start || old.y_start != current.y_start || old.x_end != current.x_end ||
        old.y_end != current.y_end)
    {
        mark(scene, old);
        mark(scene, current);
    }
}

static void mark_all(game *s)
{
    mark(s, box(0, 0, KCT_INVASION_WIDTH, KCT_INVASION_HEIGHT));
}

static void mark_hud(game *s)
{
    mark(s, box(0, 0, KCT_INVASION_WIDTH, KCT_INVASION_HUD_HEIGHT));
}

static void queue_sound(game *s, kct_guition_invasion_sound sound)
{
    // Prefer important effects when several events happen in the same frame.
    if(s->audio_available && !s->muted && sound > s->pending_sound)
        s->pending_sound = sound;
}

void kct_guition_invasion_scene_set_audio_available(game *s, bool available)
{
    s->audio_available = available;
    if(!available)
        s->pending_sound = KCT_INVASION_SOUND_NONE;
    mark(s, mute_rect());
}

kct_guition_invasion_sound kct_guition_invasion_scene_take_sound(game *s)
{
    kct_guition_invasion_sound result = s->pending_sound;
    s->pending_sound = KCT_INVASION_SOUND_NONE;
    return s->muted || !s->audio_available ? KCT_INVASION_SOUND_NONE : result;
}

static void clear_shots(game *s)
{
    memset(s->player_shots, 0, sizeof(s->player_shots));
    memset(s->enemy_shots, 0, sizeof(s->enemy_shots));
}

static void prepare_wave(game *s)
{
    s->formation_x = 52;
    s->formation_y = KCT_INVASION_FORMATION_START_Y;
    s->direction = 1;
    s->remaining = KCT_INVASION_ROWS * KCT_INVASION_COLUMNS;
    for(int r = 0; r < KCT_INVASION_ROWS; ++r)
        for(int c = 0; c < KCT_INVASION_COLUMNS; ++c)
            s->aliens[r][c] = true;
    for(int i = 0; i < KCT_INVASION_SHIELDS; ++i)
    {
        s->shields[i][0] = 0x7eu;
        s->shields[i][1] = 0xffu;
        s->shields[i][2] = 0xffu;
        s->shields[i][3] = 0xc3u;
    }
    clear_shots(s);
    s->march_ticks = s->fire_ticks = s->enemy_ticks = 0;
    s->shield_ticks = 0;
    s->saucer_ticks = SAUCER_TICKS;
    s->saucer_active = s->alternate_sprite = false;
    s->ship_x = s->target_x = KCT_INVASION_WIDTH / 2;
    mark_all(s);
}

void kct_guition_invasion_scene_initialize(game *s)
{
    memset(s, 0, sizeof(*s));
    s->wave = 1;
    s->lives = KCT_INVASION_LIVES;
    s->random_state = 0x7e21b4d3u;
    s->audio_available = true;
    s->phase = KCT_INVASION_READY;
    prepare_wave(s);
}

void kct_guition_invasion_scene_touch_report(game *s, const kct_guition_invasion_contact *contacts, size_t count)
{
    kct_guition_invasion_touch_state current[KCT_INVASION_MAX_CONTACTS] = {0};
    if(!contacts)
    {
        count = 0;
    }
    if(count > KCT_INVASION_MAX_CONTACTS)
    {
        count = KCT_INVASION_MAX_CONTACTS;
    }
    bool fire_held = false, left_held = false, right_held = false;
    bool start_requested = false, mute_requested = false, move = false;
    int target = s->target_x;
    for(size_t i = 0; i < count; ++i)
    {
        const kct_guition_invasion_contact *p = &contacts[i];
        rect point = box(p->x, p->y, 1, 1);
        bool in_fire = overlaps(point, fire_rect());
        bool in_left = overlaps(point, move_rect(false));
        bool in_right = overlaps(point, move_rect(true));
        bool in_mute = overlaps(point, mute_rect());
        bool in_play = p->x < KCT_INVASION_WIDTH && p->y >= KCT_INVASION_HUD_HEIGHT && p->y < KCT_INVASION_CONTROL_Y &&
            !overlaps(point, fire_guard_rect()) && !overlaps(point, move_guard_rect());
        bool fresh = true;
        kct_guition_invasion_touch_role role = KCT_INVASION_TOUCH_IGNORE;
        // Keep each finger's original role until it is lifted.
        for(size_t j = 0; j < s->contact_count; ++j)
        {
            if(s->contacts[j].id != p->id)
            {
                continue;
            }
            role = s->contacts[j].role;
            fresh = false;
            break;
        }
        if(fresh)
        {
            if(in_mute)
            {
                role = KCT_INVASION_TOUCH_MUTE;
            }
            else if(in_fire)
            {
                role = KCT_INVASION_TOUCH_FIRE;
            }
            else if(in_left)
            {
                role = KCT_INVASION_TOUCH_LEFT;
            }
            else if(in_right)
            {
                role = KCT_INVASION_TOUCH_RIGHT;
            }
            else if(in_play)
            {
                role = KCT_INVASION_TOUCH_MOVE;
            }
        }
        current[i] = (kct_guition_invasion_touch_state){p->id, role};
        if(role == KCT_INVASION_TOUCH_MUTE && fresh)
        {
            mute_requested = true;
        }
        if(role == KCT_INVASION_TOUCH_FIRE && in_fire)
        {
            fire_held = true;
        }
        if(role == KCT_INVASION_TOUCH_LEFT && in_left)
        {
            left_held = true;
        }
        if(role == KCT_INVASION_TOUCH_RIGHT && in_right)
        {
            right_held = true;
        }
        if(role == KCT_INVASION_TOUCH_MOVE && in_play)
        {
            if(!move)
            {
                target = clamp(p->x, 20, KCT_INVASION_WIDTH - 20);
            }
            move = true;
            if(fresh)
            {
                start_requested = true;
            }
        }
    }
    if(mute_requested && s->audio_available)
    {
        s->muted = !s->muted;
        s->pending_sound = KCT_INVASION_SOUND_NONE;
        mark(s, mute_rect());
    }
    if(start_requested && (s->phase == KCT_INVASION_READY || s->phase == KCT_INVASION_GAME_OVER))
    {
        bool muted = s->muted, available = s->audio_available;
        kct_guition_invasion_scene_initialize(s);
        s->muted = muted;
        s->audio_available = available;
        s->phase = KCT_INVASION_PLAYING;
    }
    memcpy(s->contacts, current, count * sizeof(current[0]));
    s->contact_count = count;
    bool active =
        s->phase == KCT_INVASION_PLAYING || s->phase == KCT_INVASION_NEXT_WAVE || s->phase == KCT_INVASION_BARRIER_WAVE;
    bool left = active && left_held;
    bool right = active && right_held;
    if(left || right || s->left_held || s->right_held)
    {
        // Cancel any old drag target so releasing a button stops the ship.
        s->target_x = s->ship_x;
    }
    if(active && move && !left && !right)
    {
        s->target_x = target;
    }
    if(s->left_held != left)
    {
        mark(s, move_rect(false));
    }
    if(s->right_held != right)
    {
        mark(s, move_rect(true));
    }
    s->left_held = left;
    s->right_held = right;
    bool firing = active && fire_held;
    if(s->firing != firing)
    {
        mark(s, fire_rect());
    }
    s->firing = firing;
}

static uint32_t random_next(game *s)
{
    // A deterministic generator makes gameplay reproducible in host tests.
    uint32_t x = s->random_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return s->random_state = x;
}

static void add_score(game *s, unsigned points)
{
    s->score = s->score > MAX_SCORE - points ? MAX_SCORE : s->score + points;
    mark_hud(s);
}

static void game_over(game *s)
{
    s->phase = KCT_INVASION_GAME_OVER;
    s->firing = false;
    s->left_held = s->right_held = false;
    queue_sound(s, KCT_INVASION_SOUND_LOSS);
    mark_all(s);
}

static void end_wave(game *s, bool cleared)
{
    s->phase = cleared ? KCT_INVASION_NEXT_WAVE : KCT_INVASION_BARRIER_WAVE;
    s->wave_ticks = WAVE_TICKS;
    clear_shots(s);
    s->saucer_active = false;
    queue_sound(s, cleared ? KCT_INVASION_SOUND_WAVE : KCT_INVASION_SOUND_DAMAGE);
    mark_all(s);
}

static void barrier_reached(game *s)
{
    // Reaching the shield line costs one life and starts the next wave.
    if(--s->lives == 0)
        game_over(s);
    else
        end_wave(s, false);
}

static bool shield_hit(game *s, rect area, bool upward)
{
    // Check the leading edge first so the shot cannot pass through a shield cell.
    for(int i = 0; i < KCT_INVASION_SHIELDS; ++i)
    {
        for(int n = 0; n < KCT_INVASION_SHIELD_ROWS; ++n)
        {
            int r = upward ? KCT_INVASION_SHIELD_ROWS - 1 - n : n;
            for(int c = 0; c < KCT_INVASION_SHIELD_COLUMNS; ++c)
            {
                const uint8_t mask = (uint8_t)(1u << c);
                rect cell = shield_rect(i, r, c);
                if((s->shields[i][r] & mask) && overlaps(cell, area))
                {
                    s->shields[i][r] &= (uint8_t)~mask;
                    mark(s, cell);
                    return true;
                }
            }
        }
    }
    return false;
}

static bool alien_hit(game *s, rect area)
{
    for(int r = KCT_INVASION_ROWS - 1; r >= 0; --r)
    {
        for(int c = 0; c < KCT_INVASION_COLUMNS; ++c)
        {
            if(!s->aliens[r][c])
                continue;
            rect a = alien_rect(s, r, c);
            if(!overlaps(area, a))
                continue;
            s->aliens[r][c] = false;
            --s->remaining;
            mark(s, a);
            add_score(s, (unsigned)(KCT_INVASION_ROWS - r) * 10u);
            queue_sound(s, KCT_INVASION_SOUND_HIT);
            if(s->remaining == 0)
                end_wave(s, true);
            return true;
        }
    }
    return false;
}

static void move_player_shots(game *s)
{
    for(int i = 0; i < KCT_INVASION_PLAYER_SHOTS; ++i)
    {
        shot *p = &s->player_shots[i];
        if(!p->active)
            continue;
        mark(s, shot_rect(p));
        p->y -= 3;
        rect area = shot_rect(p);
        if(p->y < KCT_INVASION_HUD_HEIGHT || shield_hit(s, area, true))
            p->active = false;
        else if(alien_hit(s, area))
            p->active = false;
        else if(s->saucer_active && overlaps(area, saucer_rect(s)))
        {
            mark(s, saucer_rect(s));
            s->saucer_active = p->active = false;
            add_score(s, 150);
            queue_sound(s, KCT_INVASION_SOUND_BONUS);
        }
        if(s->phase != KCT_INVASION_PLAYING)
            return;
        if(p->active)
            mark(s, area);
    }
}

static void move_enemy_shots(game *s)
{
    for(int i = 0; i < KCT_INVASION_ENEMY_SHOTS; ++i)
    {
        shot *p = &s->enemy_shots[i];
        if(!p->active)
            continue;
        mark(s, shot_rect(p));
        p->y += 2 + (s->wave >= 4u ? 1 : 0);
        rect area = shot_rect(p);
        if(p->y >= KCT_INVASION_CONTROL_Y || shield_hit(s, area, false))
            p->active = false;
        else if(overlaps(area, ship_rect(s)))
        {
            p->active = false;
            if(!s->shield_ticks)
            {
                --s->lives;
                mark_hud(s);
                mark(s, ship_rect(s));
                if(!s->lives)
                {
                    game_over(s);
                    return;
                }
                s->shield_ticks = SHIELD_TICKS;
                queue_sound(s, KCT_INVASION_SOUND_DAMAGE);
            }
        }
        if(p->active)
            mark(s, area);
    }
}

static void fire_player(game *s)
{
    if(s->fire_ticks)
        --s->fire_ticks;
    if(!s->firing || s->fire_ticks)
        return;
    for(int i = 0; i < KCT_INVASION_PLAYER_SHOTS; ++i)
    {
        if(s->player_shots[i].active)
            continue;
        s->player_shots[i] = (shot){s->ship_x - 1, KCT_INVASION_SHIP_Y - SHOT_HEIGHT, true};
        mark(s, shot_rect(&s->player_shots[i]));
        s->fire_ticks = FIRE_TICKS;
        queue_sound(s, KCT_INVASION_SOUND_FIRE);
        break;
    }
}

static void fire_enemy(game *s)
{
    if(s->enemy_ticks)
    {
        --s->enemy_ticks;
        return;
    }
    unsigned difficulty = s->wave > 8u ? 8u : s->wave;
    s->enemy_ticks = 100u - difficulty * 7u + random_next(s) % 25u;
    int start = (int)(random_next(s) % KCT_INVASION_COLUMNS);
    for(int n = 0; n < KCT_INVASION_COLUMNS; ++n)
    {
        int c = (start + n) % KCT_INVASION_COLUMNS;
        for(int r = KCT_INVASION_ROWS - 1; r >= 0; --r)
        {
            if(!s->aliens[r][c])
                continue;
            for(int i = 0; i < KCT_INVASION_ENEMY_SHOTS; ++i)
            {
                if(s->enemy_shots[i].active)
                    continue;
                rect a = alien_rect(s, r, c);
                s->enemy_shots[i] = (shot){a.x_start + KCT_INVASION_ALIEN_WIDTH / 2, a.y_end, true};
                mark(s, shot_rect(&s->enemy_shots[i]));
                return;
            }
            return;
        }
    }
}

static void march(game *s)
{
    // Fewer aliens and later waves shorten the interval between steps.
    unsigned interval = 9u + s->remaining * 36u / (KCT_INVASION_ROWS * KCT_INVASION_COLUMNS);
    unsigned reduction = s->wave > 8u ? 14u : (s->wave - 1u) * 2u;
    interval = interval > reduction + 6u ? interval - reduction : 6u;
    if(++s->march_ticks < interval)
        return;
    s->march_ticks = 0;
    bool turn = false;
    int dx = s->direction * 8;
    for(int r = 0; r < KCT_INVASION_ROWS; ++r)
        for(int c = 0; c < KCT_INVASION_COLUMNS; ++c)
        {
            if(!s->aliens[r][c])
                continue;
            rect a = alien_rect(s, r, c);
            mark(s, a);
            if(a.x_start + dx < 8 || a.x_end + dx > KCT_INVASION_WIDTH - 8)
                turn = true;
        }
    if(turn)
    {
        s->direction = -s->direction;
        s->formation_y += 8;
    }
    else
        s->formation_x += dx;
    s->alternate_sprite = !s->alternate_sprite;
    for(int r = 0; r < KCT_INVASION_ROWS; ++r)
        for(int c = 0; c < KCT_INVASION_COLUMNS; ++c)
        {
            if(!s->aliens[r][c])
                continue;
            rect a = alien_rect(s, r, c);
            mark(s, a);
            // End the wave at the shield line, even if the shields are destroyed.
            if(a.y_end >= KCT_INVASION_SHIELD_Y)
            {
                barrier_reached(s);
                return;
            }
        }
    queue_sound(s, KCT_INVASION_SOUND_MARCH);
}

static void move_saucer(game *s)
{
    if(s->saucer_active)
    {
        mark(s, saucer_rect(s));
        s->saucer_x += SAUCER_STEP_PIXELS;
        if(s->saucer_x >= KCT_INVASION_WIDTH)
            s->saucer_active = false;
        else
            mark(s, saucer_rect(s));
    }
    else if(s->saucer_ticks)
        --s->saucer_ticks;
    else
    {
        s->saucer_active = true;
        s->saucer_x = -SAUCER_WIDTH;
        s->saucer_ticks = SAUCER_TICKS;
    }
}

static void step(game *s)
{
    if(s->phase == KCT_INVASION_NEXT_WAVE || s->phase == KCT_INVASION_BARRIER_WAVE)
    {
        if(s->wave_ticks && --s->wave_ticks == 0)
        {
            if(s->wave < 99u)
                ++s->wave;
            int target = s->target_x;
            prepare_wave(s);
            s->target_x = target;
            s->phase = KCT_INVASION_PLAYING;
        }
        return;
    }
    if(s->phase != KCT_INVASION_PLAYING)
        return;
    rect old = ship_rect(s);
    if(s->left_held || s->right_held)
    {
        // Opposing buttons cancel each other. Use the existing movement speed.
        int direction = (int)s->right_held - (int)s->left_held;
        s->ship_x = clamp(s->ship_x + 5 * direction, 20, KCT_INVASION_WIDTH - 20);
        s->target_x = s->ship_x;
    }
    else
    {
        s->ship_x += clamp(s->target_x - s->ship_x, -5, 5);
    }
    mark_movement(s, old, ship_rect(s));
    if(s->shield_ticks && --s->shield_ticks == 0)
        mark(s, ship_rect(s));
    march(s);
    if(s->phase != KCT_INVASION_PLAYING)
        return;
    move_saucer(s);
    move_player_shots(s);
    if(s->phase != KCT_INVASION_PLAYING)
        return;
    move_enemy_shots(s);
    if(s->phase != KCT_INVASION_PLAYING)
        return;
    fire_player(s);
    fire_enemy(s);
}

void kct_guition_invasion_scene_advance(game *s, uint64_t elapsed_us)
{
    // Limit catch-up work after a slow display transfer.
    if(elapsed_us > MAX_ELAPSED_US)
        elapsed_us = MAX_ELAPSED_US;
    s->remainder_us += (uint32_t)elapsed_us;
    while(s->remainder_us >= STEP_US)
    {
        s->remainder_us -= STEP_US;
        step(s);
    }
}

bool kct_guition_invasion_scene_next_dirty(const kct_guition_invasion_scene *scene,
    kct_guition_invasion_rectangle *rectangle)
{
    for(int y = 0; y < KCT_INVASION_TILE_ROWS; ++y)
    {
        for(int x = 0; x < KCT_INVASION_TILE_COLUMNS; ++x)
        {
            if(!scene->dirty_tiles[y][x])
                continue;
            int end = x + 1;
            while(end < KCT_INVASION_TILE_COLUMNS && scene->dirty_tiles[y][end])
                ++end;
            *rectangle = (kct_guition_invasion_rectangle)
            {
                x * KCT_INVASION_TILE_WIDTH, y * KCT_INVASION_TILE_HEIGHT, end * KCT_INVASION_TILE_WIDTH,
                (y + 1) * KCT_INVASION_TILE_HEIGHT
            };
            return true;
        }
    }
    return false;
}

static bool valid_rectangle(const kct_guition_invasion_rectangle *r)
{
    return r && r->x_start >= 0 && r->y_start >= 0 && r->x_end <= KCT_INVASION_WIDTH &&
        r->y_end <= KCT_INVASION_HEIGHT && r->x_start < r->x_end && r->y_start < r->y_end;
}

void kct_guition_invasion_scene_clear_dirty(kct_guition_invasion_scene *scene, const kct_guition_invasion_rectangle *r)
{
    if(!valid_rectangle(r) || r->x_start % KCT_INVASION_TILE_WIDTH || r->x_end % KCT_INVASION_TILE_WIDTH ||
        r->y_start % KCT_INVASION_TILE_HEIGHT || r->y_end % KCT_INVASION_TILE_HEIGHT)
        return;
    for(int y = r->y_start / KCT_INVASION_TILE_HEIGHT; y < r->y_end / KCT_INVASION_TILE_HEIGHT; ++y)
        for(int x = r->x_start / KCT_INVASION_TILE_WIDTH; x < r->x_end / KCT_INVASION_TILE_WIDTH; ++x)
            scene->dirty_tiles[y][x] = false;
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
    const kct_guition_invasion_rectangle *clip;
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
        return;
    for(int row = y0; row < y1; ++row)
    {
        uint16_t *out = c->pixels + (size_t)(row - c->clip->y_start) * c->stride + (size_t)(x0 - c->clip->x_start);
        for(int col = x0; col < x1; ++col)
            *out++ = colour;
    }
}

static void draw_rect(const canvas *c, kct_guition_invasion_rectangle r, uint16_t colour)
{
    fill(c, r.x_start, r.y_start, r.x_end - r.x_start, r.y_end - r.y_start, colour);
}

static void text(const canvas *c, int x, int y, int scale, const char *s, uint16_t colour)
{
    for(; *s; ++s, x += 6 * scale)
    {
        int index = *s >= '0' && *s <= '9' ? *s - '0' : (*s >= 'A' && *s <= 'Z' ? *s - 'A' + 10 : -1);
        if(index < 0)
            continue;
        for(int row = 0; row < 7; ++row)
            for(int col = 0; col < 5; ++col)
                if(glyphs[index][row] & (1u << (4 - col)))
                    fill(c, x + col * scale, y + row * scale, scale, scale, colour);
    }
}

static void centred(const canvas *c, int centre, int y, int scale, const char *s, uint16_t colour)
{
    text(c, centre - ((int)strlen(s) * 6 - 1) * scale / 2, y, scale, s, colour);
}

static void draw_control_button(const canvas *c, rect area, const char *label, bool pressed)
{
    const uint16_t green = 0x07e0, yellow = 0xffe0, black = 0x0000, white = 0xffff;
    draw_rect(c, area, pressed ? yellow : green);
    fill(c, area.x_start + 1, area.y_start + 1, area.x_end - area.x_start - 2, area.y_end - area.y_start - 2,
        pressed ? green : black);
    centred(c, (area.x_start + area.x_end) / 2, area.y_start + 7, 2, label, pressed ? black : white);
}

// Two animation frames for each alien shape. Each bit is a two-pixel block.
static const uint16_t alien_pixels[3][2][8] =
{
    {{0x084,0x048,0x0fc,0x1b6,0x3ff,0x2fd,0x284,0x0c6},
     {0x084,0x249,0x1fe,0x1b6,0x3ff,0x0fc,0x108,0x210}},
    {{0x038,0x07c,0x0fe,0x1db,0x1ff,0x054,0x0aa,0x101},
     {0x038,0x07c,0x0fe,0x1db,0x1ff,0x0aa,0x145,0x082}},
    {{0x0fc,0x3ff,0x7ff,0x666,0x7ff,0x399,0x0c6,0x183},
     {0x0fc,0x3ff,0x7ff,0x666,0x7ff,0x099,0x3c6,0x230}}
};
static const uint16_t ship_pixels[8] =
{
    0x0080,0x01c0,0x01c0,0x0ff8,0x1ffc,0x3ffe,0x7fff,0x7fff
};
static const uint16_t saucer_pixels[5] = {0x03f0, 0x0ffc, 0x3fff, 0x36db, 0x0c30};

static void sprite(const canvas *c, rect area, const uint16_t *rows, int width, int height, uint16_t colour)
{
    if(!overlaps(*c->clip, area))
        return;
    for(int y = 0; y < height; ++y)
        for(int x = 0; x < width; ++x)
            if(rows[y] & (1u << (width - 1 - x)))
                fill(c, area.x_start + x * 2, area.y_start + y * 2, 2, 2, colour);
}

bool kct_guition_invasion_scene_render(const game *s, const rect *r, uint16_t *pixels, size_t capacity)
{
    if(!s || !pixels || !valid_rectangle(r))
        return false;
    size_t stride = (size_t)(r->x_end - r->x_start);
    if(capacity < stride * (size_t)(r->y_end - r->y_start))
        return false;
    const canvas c = {r, pixels, stride};
    const uint16_t black = 0x0000, white = 0xffff, green = 0x07e0, cyan = 0x07ff, yellow = 0xffe0, red = 0xf800,
                   grey = 0x7bef;
    draw_rect(&c, *r, black);
    // Avoid formatting text when only the playfield needs refreshing.
    if(r->y_start < KCT_INVASION_HUD_HEIGHT)
    {
        char value[16];
        text(&c, 8, 4, 1, "SCORE", grey);
        (void)snprintf(value, sizeof(value), "%06lu", (unsigned long)s->score);
        text(&c, 8, 14, 2, value, white);
        centred(&c, 224, 8, 2, "INVASION", green);
        (void)snprintf(value, sizeof(value), "WAVE %u", s->wave);
        text(&c, 310, 4, 1, value, cyan);
        (void)snprintf(value, sizeof(value), "LIVES %u", s->lives);
        text(&c, 310, 16, 1, value, white);
        draw_rect(&c, mute_rect(), grey);
        fill(&c, KCT_INVASION_MUTE_X + 1, KCT_INVASION_MUTE_Y + 1, KCT_INVASION_MUTE_WIDTH - 2,
            KCT_INVASION_MUTE_HEIGHT - 2, black);
        centred(&c, KCT_INVASION_MUTE_X + KCT_INVASION_MUTE_WIDTH / 2, s->audio_available && !s->muted ? 9 : 12,
            s->audio_available && !s->muted ? 2 : 1, !s->audio_available ? "NO AUDIO" : (s->muted ? "UNMUTE" : "MUTE"),
            white);
        fill(&c, 0, KCT_INVASION_HUD_HEIGHT - 1, KCT_INVASION_WIDTH, 1, green);
    }
    for(int i = 0; i < KCT_INVASION_SHIELDS; ++i)
        for(int row = 0; row < KCT_INVASION_SHIELD_ROWS; ++row)
            for(int col = 0; col < KCT_INVASION_SHIELD_COLUMNS; ++col)
                if(s->shields[i][row] & (1u << col))
                    draw_rect(&c, shield_rect(i, row, col), green);
    for(int row = 0; row < KCT_INVASION_ROWS; ++row)
    {
        int shape = row < 2 ? row : 2;
        uint16_t colour = row == 0 ? yellow : (row == 1 ? cyan : green);
        for(int col = 0; col < KCT_INVASION_COLUMNS; ++col)
            if(s->aliens[row][col])
                sprite(&c, alien_rect(s, row, col), alien_pixels[shape][s->alternate_sprite ? 1 : 0], 11, 8, colour);
    }
    if(s->saucer_active)
        sprite(&c, saucer_rect(s), saucer_pixels, 14, 5, red);
    for(int i = 0; i < KCT_INVASION_PLAYER_SHOTS; ++i)
        if(s->player_shots[i].active)
            draw_rect(&c, shot_rect(&s->player_shots[i]), white);
    for(int i = 0; i < KCT_INVASION_ENEMY_SHOTS; ++i)
        if(s->enemy_shots[i].active)
            draw_rect(&c, shot_rect(&s->enemy_shots[i]), red);
    if(s->lives)
        sprite(&c, ship_rect(s), ship_pixels, 15, 8, s->shield_ticks ? cyan : white);
    // Keep the controls separate from the moving sprites and projectiles.
    if(r->y_end > KCT_INVASION_CONTROL_Y)
    {
        fill(&c, 0, KCT_INVASION_CONTROL_Y, KCT_INVASION_WIDTH, KCT_INVASION_HEIGHT - KCT_INVASION_CONTROL_Y, black);
        fill(&c, 0, KCT_INVASION_CONTROL_Y, KCT_INVASION_WIDTH, 1, green);
        draw_control_button(&c, fire_rect(), "FIRE", s->firing);
        draw_control_button(&c, move_rect(false), "LEFT", s->left_held);
        draw_control_button(&c, move_rect(true), "RIGHT", s->right_held);
        centred(&c, KCT_INVASION_WIDTH / 2, 246, 1, "DRAG TO MOVE", grey);
        centred(&c, KCT_INVASION_WIDTH / 2, 258, 1, "PRESS FIRE", grey);
    }
    if(s->phase != KCT_INVASION_PLAYING)
    {
        fill(&c, 73, 102, 334, 92, green);
        fill(&c, 75, 104, 330, 88, black);
        const char *title = s->phase == KCT_INVASION_READY ?
            "INVASION" :
            (s->phase == KCT_INVASION_NEXT_WAVE ? "WAVE CLEAR" :
                                                  (s->phase == KCT_INVASION_BARRIER_WAVE ? "WAVE RESET" : "GAME OVER"));
        centred(&c, 240, 113, 3, title, green);
        const char *prompt = s->phase == KCT_INVASION_READY ?
            "TAP TO START" :
            (s->phase == KCT_INVASION_NEXT_WAVE ?
                    "NEXT WAVE" :
                    (s->phase == KCT_INVASION_BARRIER_WAVE ? "LIFE LOST - NEXT WAVE" : "TAP TO REPLAY"));
        centred(&c, 240, 144, 2, prompt, white);
        centred(&c, 240, 173, 1, "DRAG OR USE LEFT AND RIGHT", grey);
    }
    return true;
}

// End of file.
