///
/// @file kct_guition_invasion_scene_test.c
///
/// @brief Test Invasion gameplay, touch controls, screen rendering and sound generation.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "kct_guition_invasion_scene.h"
#include "kct_guition_invasion_sound.h"

typedef kct_guition_invasion_scene game;
typedef kct_guition_invasion_rectangle rect;
typedef kct_guition_invasion_shot shot;

static void touch(game *s, bool pressed, uint16_t x, uint16_t y)
{
    const kct_guition_invasion_contact point =
    {
        x,
        y,
        0
    };

    kct_guition_invasion_scene_touch_report(s, &point, pressed ? 1u : 0u);
}

static void move_and_fire(game *s, uint16_t x, uint16_t y)
{
    const kct_guition_invasion_contact points[] =
    {
        {x, y, 0},
        {48, 256, 1}
    };

    kct_guition_invasion_scene_touch_report(s, points, 2);
}

static void start(game *s)
{
    kct_guition_invasion_scene_initialize(s);
    touch(s, true, 240, 200);
    touch(s, false, 0, 0);
    assert(s->phase == KCT_INVASION_PLAYING);
    s->enemy_ticks = 1000;
}

static void test_controls(void)
{
    game s;
    kct_guition_invasion_scene_initialize(&s);
    assert(s.phase == KCT_INVASION_READY && s.lives == 5 && s.remaining == 40);
    touch(&s, true, 440, 16);
    assert(s.muted && s.phase == KCT_INVASION_READY && !s.firing);
    touch(&s, true, 100, 250);
    assert(s.phase == KCT_INVASION_READY && s.muted);
    touch(&s, false, 0, 0);
    touch(&s, true, 470, 200);
    assert(s.phase == KCT_INVASION_PLAYING && s.muted && !s.firing);
    kct_guition_invasion_scene_advance(&s, 10000);
    assert(!s.player_shots[0].active);
    move_and_fire(&s, 470, 200);
    assert(s.firing && s.target_x == 460);
    for(int i = 0; i < 50; ++i)
        kct_guition_invasion_scene_advance(&s, 10000);
    assert(s.ship_x == 460);
    assert(s.player_shots[0].active);
    assert(kct_guition_invasion_scene_take_sound(&s) == KCT_INVASION_SOUND_NONE);
    touch(&s, false, 0, 0);
    assert(!s.firing);
    touch(&s, true, 440, 16);
    assert(!s.muted && !s.firing);
    touch(&s, true, 440, 16);
    assert(!s.muted);
    touch(&s, false, 0, 0);
    kct_guition_invasion_scene_set_audio_available(&s, false);
    touch(&s, true, 440, 16);
    assert(!s.muted && !s.firing);
}

static void test_fire_controls(void)
{
    game s;
    kct_guition_invasion_scene_initialize(&s);
    touch(&s, true, 48, 256);
    assert(s.phase == KCT_INVASION_READY && !s.firing);
    touch(&s, false, 0, 0);
    start(&s);
    touch(&s, true, 48, 256);
    assert(s.firing && s.target_x == 240);
    kct_guition_invasion_scene_advance(&s, 10000);
    assert(s.player_shots[0].active);
    assert(kct_guition_invasion_scene_take_sound(&s) == KCT_INVASION_SOUND_FIRE);
    touch(&s, true, 150, 220);
    assert(!s.firing && s.target_x == 240);
    touch(&s, false, 0, 0);
    touch(&s, true, 300, 220);
    assert(!s.firing && s.target_x == 300);
    touch(&s, true, 48, 256);
    assert(!s.firing && s.target_x == 300);
    move_and_fire(&s, 390, 220);
    assert(s.firing && s.target_x == 390);
    const kct_guition_invasion_contact reversed[] = {{48, 256, 1}, {180, 220, 0}, {440, 16, 3}};
    kct_guition_invasion_scene_touch_report(&s, reversed, 3);
    assert(s.firing && s.target_x == 180 && s.muted);
    kct_guition_invasion_scene_touch_report(&s, reversed, 3);
    assert(s.muted && s.firing);
    kct_guition_invasion_scene_touch_report(&s, reversed, 1);
    assert(s.firing && s.target_x == 180);
    kct_guition_invasion_scene_touch_report(&s, reversed + 1, 1);
    assert(!s.firing && s.target_x == 180);
    kct_guition_invasion_scene_touch_report(&s, NULL, 0);
    assert(!s.firing && s.contact_count == 0);
}

static void test_fire_guard(void)
{
    game s;
    const int right = KCT_INVASION_FIRE_X + KCT_INVASION_FIRE_WIDTH + KCT_INVASION_FIRE_GUARD_PIXELS;
    const int top = KCT_INVASION_FIRE_Y - KCT_INVASION_FIRE_GUARD_PIXELS;
    const int fire_right = KCT_INVASION_FIRE_X + KCT_INVASION_FIRE_WIDTH;
    const int fire_bottom = KCT_INVASION_FIRE_Y + KCT_INVASION_FIRE_HEIGHT;

    kct_guition_invasion_scene_initialize(&s);
    touch(&s, true, (uint16_t)(right - 1), 250);
    assert(s.phase == KCT_INVASION_READY && !s.firing);
    touch(&s, true, 200, 200);
    assert(s.phase == KCT_INVASION_READY && !s.firing);
    start(&s);

    // Check every visible pixel in the guard, including the screen edges.
    for(int y = top; y < KCT_INVASION_HEIGHT; ++y)
    {
        for(int x = 0; x < right; ++x)
        {
            const bool in_button =
                x >= KCT_INVASION_FIRE_X && x < fire_right && y >= KCT_INVASION_FIRE_Y && y < fire_bottom;
            touch(&s, true, (uint16_t)x, (uint16_t)y);
            assert(s.target_x == 240 && s.firing == in_button);
            touch(&s, false, 0, 0);
        }
    }

    // An ignored finger cannot start moving or firing until lifted.
    touch(&s, true, (uint16_t)(right - 1), 250);
    touch(&s, true, 48, 256);
    assert(!s.firing && s.target_x == 240);
    touch(&s, true, 300, 200);
    assert(!s.firing && s.target_x == 240);
    touch(&s, false, 0, 0);

    // Movement remains available immediately outside the guard.
    touch(&s, true, (uint16_t)right, 220);
    assert(s.target_x == right && !s.firing);
    touch(&s, false, 0, 0);
    touch(&s, true, 0, (uint16_t)(top - 1));
    assert(s.target_x == 20 && !s.firing);
    touch(&s, true, (uint16_t)(right - 1), (uint16_t)top);
    assert(s.target_x == 20 && !s.firing);
    touch(&s, true, 300, 200);
    assert(s.target_x == 300 && !s.firing);
    touch(&s, false, 0, 0);

    // A misplaced firing finger must not override a steering finger.
    const kct_guition_invasion_contact contacts[] =
    {
        {(uint16_t)(right - 1), 250, 1}, {350, 200, 0}
    };
    kct_guition_invasion_scene_touch_report(&s, contacts, 2);
    assert(s.target_x == 350 && !s.firing);
    touch(&s, false, 0, 0);
    move_and_fire(&s, 380, 200);
    assert(s.target_x == 380 && s.firing);
}

static void test_march_and_fire(void)
{
    game s;
    start(&s);
    s.march_ticks = 44;
    int x = s.formation_x;
    kct_guition_invasion_scene_advance(&s, 10000);
    assert(s.formation_x == x + 8 && s.alternate_sprite);
    assert(kct_guition_invasion_scene_take_sound(&s) == KCT_INVASION_SOUND_MARCH);
    s.formation_x = 142;
    s.march_ticks = 44;
    int y = s.formation_y;
    kct_guition_invasion_scene_advance(&s, 10000);
    assert(s.direction == -1 && s.formation_y == y + 8);
    s.enemy_ticks = 0;
    kct_guition_invasion_scene_advance(&s, 10000);
    assert(s.enemy_shots[0].active);
    assert(s.enemy_shots[0].y == s.formation_y + 3 * KCT_INVASION_ALIEN_Y_SPACING + KCT_INVASION_ALIEN_HEIGHT);
    touch(&s, true, 48, 256);
    kct_guition_invasion_scene_advance(&s, 10000);
    assert(s.player_shots[0].active);
    assert(kct_guition_invasion_scene_take_sound(&s) == KCT_INVASION_SOUND_FIRE);
}

static void test_hits_and_shields(void)
{
    game s;
    start(&s);
    s.player_shots[0] = (shot){s.formation_x + 10, s.formation_y + 3 * 24 + 16, true};
    kct_guition_invasion_scene_advance(&s, 10000);
    assert(!s.aliens[3][0] && s.remaining == 39 && s.score == 10);
    assert(!s.player_shots[0].active);
    assert(kct_guition_invasion_scene_take_sound(&s) == KCT_INVASION_SOUND_HIT);
    s.player_shots[0] = (shot){51, KCT_INVASION_SHIELD_Y + 24, true};
    kct_guition_invasion_scene_advance(&s, 10000);
    assert(!s.player_shots[0].active && s.shields[0][3] == 0xc2);
    s.enemy_shots[0] = (shot){57, KCT_INVASION_SHIELD_Y - 8, true};
    kct_guition_invasion_scene_advance(&s, 10000);
    assert(!s.enemy_shots[0].active && s.shields[0][0] == 0x7c);
    s.saucer_active = true;
    s.saucer_x = 50;
    s.player_shots[0] = (shot){60, 46, true};
    kct_guition_invasion_scene_advance(&s, 10000);
    assert(!s.saucer_active && s.score == 160);
    assert(kct_guition_invasion_scene_take_sound(&s) == KCT_INVASION_SOUND_BONUS);
}

static void test_wave_and_loss(void)
{
    game s;
    start(&s);
    memset(s.aliens, 0, sizeof(s.aliens));
    s.aliens[0][0] = true;
    s.remaining = 1;
    s.player_shots[0] = (shot){s.formation_x + 10, s.formation_y + 16, true};
    kct_guition_invasion_scene_advance(&s, 10000);
    assert(s.phase == KCT_INVASION_NEXT_WAVE && s.score == 40);
    assert(kct_guition_invasion_scene_take_sound(&s) == KCT_INVASION_SOUND_WAVE);

    for(int i = 0; i < 120; ++i)
    {
        kct_guition_invasion_scene_advance(&s, 10000);
    }

    assert(s.phase == KCT_INVASION_PLAYING && s.wave == 2 && s.remaining == 40 && s.score == 40);
    s.enemy_shots[0] = (shot){s.ship_x, KCT_INVASION_SHIP_Y - 8, true};
    kct_guition_invasion_scene_advance(&s, 10000);
    assert(s.lives == 4 && s.shield_ticks > 0);
    assert(kct_guition_invasion_scene_take_sound(&s) == KCT_INVASION_SOUND_DAMAGE);
    s.enemy_shots[0] = (shot){s.ship_x, KCT_INVASION_SHIP_Y - 8, true};
    kct_guition_invasion_scene_advance(&s, 10000);
    assert(s.lives == 4);
    s.shield_ticks = 0;
    s.lives = 1;
    s.enemy_shots[0] = (shot){s.ship_x, KCT_INVASION_SHIP_Y - 8, true};
    kct_guition_invasion_scene_advance(&s, 10000);
    assert(s.phase == KCT_INVASION_GAME_OVER && s.lives == 0);
    assert(kct_guition_invasion_scene_take_sound(&s) == KCT_INVASION_SOUND_LOSS);
    touch(&s, true, 440, 16);
    assert(s.muted && s.phase == KCT_INVASION_GAME_OVER);
    touch(&s, false, 0, 0);
    touch(&s, true, 240, 200);
    assert(s.phase == KCT_INVASION_PLAYING && s.muted && s.score == 0 && s.lives == 5);
}

static void test_saucer_speed(void)
{
    game s;
    start(&s);
    s.saucer_active = true;
    s.saucer_x = -28;

    for(int i = 0; i < 100; ++i)
    {
        kct_guition_invasion_scene_advance(&s, 10000);
    }

    assert(s.saucer_active && s.saucer_x == 72);
    s.saucer_x = KCT_INVASION_WIDTH - 1;
    kct_guition_invasion_scene_advance(&s, 10000);
    assert(!s.saucer_active);
}

static void test_barrier_reset(void)
{
    game s;
    start(&s);
    s.wave = 3;
    s.score = 350;
    s.shields[0][0] = 0;
    s.aliens[0][0] = false;
    --s.remaining;
    s.formation_y = KCT_INVASION_SHIELD_Y - 3 * KCT_INVASION_ALIEN_Y_SPACING - KCT_INVASION_ALIEN_HEIGHT - 1;
    s.march_ticks = 44;
    kct_guition_invasion_scene_advance(&s, 10000);
    assert(s.phase == KCT_INVASION_PLAYING && s.lives == 5);
    // Descending across the shield line costs one life, even with many aliens.
    s.formation_x = 142;
    s.formation_y -= 7; // The next descent reaches the shield line exactly.
    s.march_ticks = 44;
    s.shield_ticks = 50;
    s.saucer_active = true;
    s.player_shots[0] = (shot){100, 100, true};
    s.enemy_shots[0] = (shot){100, 120, true};
    kct_guition_invasion_scene_advance(&s, 10000);
    assert(s.phase == KCT_INVASION_BARRIER_WAVE && s.lives == 4 && s.wave == 3);
    assert(s.score == 350 && !s.saucer_active);
    assert(!s.player_shots[0].active && !s.enemy_shots[0].active);
    assert(kct_guition_invasion_scene_take_sound(&s) == KCT_INVASION_SOUND_DAMAGE);

    for(int i = 0; i < 119; ++i)
    {
        kct_guition_invasion_scene_advance(&s, 10000);
    }

    assert(s.phase == KCT_INVASION_BARRIER_WAVE && s.lives == 4);
    kct_guition_invasion_scene_advance(&s, 10000);
    assert(s.phase == KCT_INVASION_PLAYING && s.wave == 4 && s.score == 350);
    assert(s.lives == 4 && s.remaining == 40 && s.aliens[0][0]);
    assert(s.shields[0][0] == 0x7e && s.formation_y == KCT_INVASION_FORMATION_START_Y);
    // Every further breach advances the wave, unless the final life is lost.
    for(unsigned life = 4; life > 0; --life)
    {
        unsigned previous_wave = s.wave;
        memset(s.shields, 0, sizeof(s.shields));
        s.formation_y = KCT_INVASION_SHIELD_Y - 3 * KCT_INVASION_ALIEN_Y_SPACING - KCT_INVASION_ALIEN_HEIGHT;
        s.march_ticks = 44;
        kct_guition_invasion_scene_advance(&s, 10000);
        assert(s.lives == life - 1);
        if(life == 1)
        {
            assert(s.phase == KCT_INVASION_GAME_OVER);
            assert(kct_guition_invasion_scene_take_sound(&s) == KCT_INVASION_SOUND_LOSS);
        }
        else
        {
            assert(s.phase == KCT_INVASION_BARRIER_WAVE);

            for(int i = 0; i < 120; ++i)
            {
                kct_guition_invasion_scene_advance(&s, 10000);
            }

            assert(s.phase == KCT_INVASION_PLAYING && s.wave == previous_wave + 1);
            assert(s.formation_y == KCT_INVASION_FORMATION_START_Y && s.remaining == 40);
        }
    }

    touch(&s, true, 240, 220);
    assert(s.phase == KCT_INVASION_PLAYING && s.lives == 5 && s.wave == 1 && s.score == 0);
}

static uint16_t partial[KCT_INVASION_WIDTH * KCT_INVASION_HEIGHT];
static uint16_t full[KCT_INVASION_WIDTH * KCT_INVASION_HEIGHT];
static uint16_t tile[KCT_INVASION_BUFFER_PIXELS];

static void compare_render(game *s)
{
    rect r;
    unsigned count = 0;

    while(kct_guition_invasion_scene_next_dirty(s, &r))
    {
        assert(++count <= KCT_INVASION_TILE_COLUMNS * KCT_INVASION_TILE_ROWS);
        int w = r.x_end - r.x_start;
        assert(kct_guition_invasion_scene_render(s, &r, tile, KCT_INVASION_BUFFER_PIXELS));

        for(int y = r.y_start; y < r.y_end; ++y)
        {
            memcpy(partial + y * KCT_INVASION_WIDTH + r.x_start, tile + (y - r.y_start) * w, (size_t)w * sizeof(*tile));
        }

        kct_guition_invasion_scene_clear_dirty(s, &r);
    }

    r = (rect){0, 0, KCT_INVASION_WIDTH, KCT_INVASION_HEIGHT};
    assert(kct_guition_invasion_scene_render(s, &r, full, sizeof(full) / sizeof(*full)));
    assert(memcmp(partial, full, sizeof(full)) == 0);
}

static void test_direction_buttons(void)
{
    game s;
    const uint16_t left = KCT_INVASION_LEFT_X + KCT_INVASION_MOVE_WIDTH / 2;
    const uint16_t right = KCT_INVASION_RIGHT_X + KCT_INVASION_MOVE_WIDTH / 2;
    const uint16_t y = KCT_INVASION_MOVE_Y + KCT_INVASION_MOVE_HEIGHT / 2;
    kct_guition_invasion_scene_initialize(&s);
    touch(&s, true, left, y);
    assert(s.phase == KCT_INVASION_READY && !s.left_held);
    touch(&s, false, 0, 0);
    start(&s);
    compare_render(&s);

    // A direction button overrides the previous drag target without jumping.
    touch(&s, true, 450, 200);
    touch(&s, false, 0, 0);
    touch(&s, true, left, y);
    assert(s.left_held && !s.right_held && s.target_x == 240);
    compare_render(&s);
    assert(full[KCT_INVASION_MOVE_Y * KCT_INVASION_WIDTH + KCT_INVASION_LEFT_X] == 0xffe0);
    kct_guition_invasion_scene_advance(&s, 30000);
    assert(s.ship_x == 225);
    touch(&s, false, 0, 0);
    assert(!s.left_held);
    kct_guition_invasion_scene_advance(&s, 30000);
    assert(s.ship_x == 225 && s.target_x == 225);
    compare_render(&s);
    assert(full[KCT_INVASION_MOVE_Y * KCT_INVASION_WIDTH + KCT_INVASION_LEFT_X] == 0x07e0);

    // Movement and firing can happen together, regardless of contact order.
    const kct_guition_invasion_contact right_fire[] = {{48, 256, 1}, {right, y, 2}};
    kct_guition_invasion_scene_touch_report(&s, right_fire, 2);
    assert(s.right_held && s.firing);
    kct_guition_invasion_scene_advance(&s, 30000);
    assert(s.ship_x == 240 && s.player_shots[0].active);
    compare_render(&s);
    kct_guition_invasion_scene_touch_report(&s, right_fire, 1);
    assert(!s.right_held && s.firing);
    kct_guition_invasion_scene_advance(&s, 10000);
    assert(s.ship_x == 240);
    touch(&s, false, 0, 0);

    const kct_guition_invasion_contact both[] = {{left, y, 0}, {right, y, 1}};
    kct_guition_invasion_scene_touch_report(&s, both, 2);
    assert(s.left_held && s.right_held);
    kct_guition_invasion_scene_advance(&s, 10000);
    assert(s.ship_x == 240);
    compare_render(&s);
    touch(&s, false, 0, 0);

    // Slipping off a steering button cannot turn the finger into a drag.
    touch(&s, true, left, y);
    touch(&s, true, 460, 200);
    assert(!s.left_held && !s.right_held && s.target_x == 240);
    touch(&s, false, 0, 0);
    touch(&s, true, 460, 200);
    assert(s.target_x == 460);
    touch(&s, false, 0, 0);

    // Clamp motion at both edges of the playfield.
    s.ship_x = s.target_x = 22;
    touch(&s, true, left, y);
    kct_guition_invasion_scene_advance(&s, 10000);
    assert(s.ship_x == 20);
    touch(&s, false, 0, 0);
    s.ship_x = s.target_x = 458;
    touch(&s, true, right, y);
    kct_guition_invasion_scene_advance(&s, 10000);
    assert(s.ship_x == 460);
    touch(&s, false, 0, 0);
}

static void test_direction_guard(void)
{
    game s;
    start(&s);
    const int top = KCT_INVASION_MOVE_Y - KCT_INVASION_MOVE_GUARD_PIXELS;
    const int start_x = KCT_INVASION_LEFT_X - KCT_INVASION_MOVE_GUARD_PIXELS;
    // Check the guard, the button gap and the central instructions.
    for(int y = top; y < KCT_INVASION_HEIGHT; ++y)
    {
        for(int x = start_x; x < KCT_INVASION_WIDTH; ++x)
        {
            bool in_y = y >= KCT_INVASION_MOVE_Y && y < KCT_INVASION_MOVE_Y + KCT_INVASION_MOVE_HEIGHT;
            bool in_left = in_y && x >= KCT_INVASION_LEFT_X && x < KCT_INVASION_LEFT_X + KCT_INVASION_MOVE_WIDTH;
            bool in_right = in_y && x >= KCT_INVASION_RIGHT_X && x < KCT_INVASION_RIGHT_X + KCT_INVASION_MOVE_WIDTH;
            touch(&s, true, (uint16_t)x, (uint16_t)y);
            assert(s.target_x == 240 && s.left_held == in_left && s.right_held == in_right && !s.firing);
            touch(&s, false, 0, 0);
        }
    }
    touch(&s, true, 240, 250);
    assert(s.target_x == 240 && !s.left_held && !s.right_held);
    touch(&s, true, 420, 200);
    assert(s.target_x == 240);
    touch(&s, false, 0, 0);
    touch(&s, true, 420, (uint16_t)(top - 1));
    assert(s.target_x == 420);
}

static void test_render_and_stress(void)
{
    game s;
    kct_guition_invasion_scene_initialize(&s);
    compare_render(&s);
    assert(!kct_guition_invasion_scene_render(&s, &(rect){-1, 0, 1, 1}, tile, 10));
    assert(!kct_guition_invasion_scene_render(&s, &(rect){0, 0, 4, 4}, tile, 15));
    touch(&s, true, 240, 220);
    compare_render(&s);
    move_and_fire(&s, 240, 220);
    compare_render(&s);
    touch(&s, true, 240, 220);
    compare_render(&s);

    for(int i = 0; i < 12000; ++i)
    {
        if(i % 151 == 0 || s.phase == KCT_INVASION_GAME_OVER)
        {
            touch(&s, false, 0, 0);
            move_and_fire(&s, (uint16_t)((i * 31) % 480), 220);
        }

        if(i % 337 == 0)
        {
            touch(&s, false, 0, 0);
            touch(&s, true, 440, 16);
            compare_render(&s);
            touch(&s, false, 0, 0);
            move_and_fire(&s, 240, 220);
        }

        kct_guition_invasion_scene_advance(&s, 16667);
        unsigned remaining = 0;

        for(int r = 0; r < KCT_INVASION_ROWS; ++r)
        {
            for(int c = 0; c < KCT_INVASION_COLUMNS; ++c)
            {
                remaining += s.aliens[r][c];
            }
        }

        assert(remaining == s.remaining && s.lives <= KCT_INVASION_LIVES && s.ship_x >= 20 && s.ship_x <= 460);

        if(i % 7 == 0)
        {
            compare_render(&s);
        }
    }

    compare_render(&s);
    // Large elapsed times cannot cause an unbounded catch-up loop.
    kct_guition_invasion_scene_advance(&s, UINT64_MAX);
    assert(s.remainder_us < 10000);
    compare_render(&s);
}

static void test_sound(void)
{
    static int16_t pcm[KCT_INVASION_AUDIO_MAX_FRAMES * KCT_INVASION_AUDIO_CHANNELS + 2];

    for(int sound = KCT_INVASION_SOUND_MARCH; sound <= KCT_INVASION_SOUND_LOSS; ++sound)
    {
        memset(pcm, 0, sizeof(pcm));
        pcm[KCT_INVASION_AUDIO_MAX_FRAMES * 2] = 1234;
        size_t n =
            kct_guition_invasion_sound_render((kct_guition_invasion_sound)sound, pcm, KCT_INVASION_AUDIO_MAX_FRAMES);
        assert(n > 0 && n <= KCT_INVASION_AUDIO_MAX_FRAMES);
        assert(pcm[0] == 0 && pcm[2 * n - 1] == 0);
        bool nonzero = false;

        for(size_t i = 0; i < n; ++i)
        {
            assert(pcm[2 * i] == pcm[2 * i + 1]);
            assert(pcm[2 * i] >= -4000 && pcm[2 * i] <= 4000);
            nonzero |= pcm[2 * i] != 0;
        }

        assert(nonzero && pcm[KCT_INVASION_AUDIO_MAX_FRAMES * 2] == 1234);
        assert(!kct_guition_invasion_sound_render((kct_guition_invasion_sound)sound, pcm, n - 1));
    }

    assert(!kct_guition_invasion_sound_render(KCT_INVASION_SOUND_NONE, pcm, 4410));
}

int main(void)
{
    test_controls();
    test_fire_controls();
    test_fire_guard();
    test_march_and_fire();
    test_hits_and_shields();
    test_wave_and_loss();
    test_saucer_speed();
    test_barrier_reset();
    test_direction_buttons();
    test_direction_guard();
    test_render_and_stress();
    test_sound();
    puts("Invasion: all twelve native test groups passed.");

    return 0;
}

// End of file.
