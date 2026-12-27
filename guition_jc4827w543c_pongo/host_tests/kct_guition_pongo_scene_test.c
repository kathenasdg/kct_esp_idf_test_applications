///
/// @file kct_guition_pongo_scene_test.c
///
/// @brief Test Pongo gameplay, touch controls, screen rendering and sound generation.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include "kct_guition_pongo_scene.h"
#include "kct_guition_pongo_sound.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static uint16_t incremental[KCT_PONGO_WIDTH * KCT_PONGO_HEIGHT];
static uint16_t full[KCT_PONGO_WIDTH * KCT_PONGO_HEIGHT];
static uint16_t tile[KCT_PONGO_BUFFER_PIXELS];

static unsigned flush(kct_guition_pongo_scene *scene)
{
    unsigned count = 0;
    kct_guition_pongo_rectangle r;
    while(kct_guition_pongo_scene_next_dirty(scene, &r))
    {
        assert(++count <= KCT_PONGO_TILE_ROWS * KCT_PONGO_TILE_COLUMNS);
        size_t width = (size_t)(r.x_end - r.x_start);
        assert(kct_guition_pongo_scene_render(scene, &r, tile, KCT_PONGO_BUFFER_PIXELS));

        for(int y = r.y_start; y < r.y_end; ++y)
        {
            memcpy(incremental + y * KCT_PONGO_WIDTH + r.x_start, tile + (y - r.y_start) * width,
                width * sizeof(uint16_t));
        }

        kct_guition_pongo_scene_clear_dirty(scene, &r);
    }

    return count;
}

static void check_render(kct_guition_pongo_scene *scene)
{
    flush(scene);
    const kct_guition_pongo_rectangle screen = {0, 0, KCT_PONGO_WIDTH, KCT_PONGO_HEIGHT};
    assert(kct_guition_pongo_scene_render(scene, &screen, full, sizeof(full) / sizeof(full[0])));
    assert(memcmp(incremental, full, sizeof(full)) == 0);
}

static void advance(kct_guition_pongo_scene *s, unsigned milliseconds)
{
    for(unsigned i = 0; i < milliseconds; i += 5)
    {
        kct_guition_pongo_scene_advance(s, 5000);
    }
}

static void start(kct_guition_pongo_scene *s)
{
    kct_guition_pongo_scene_initialize(s);
    kct_guition_pongo_scene_touch(s, true, 20, 152);
    assert(s->phase == KCT_PONGO_SERVE);
    advance(s, 800);
    assert(s->phase == KCT_PONGO_PLAYING);
}

static void test_touch_and_serve(void)
{
    kct_guition_pongo_scene s;
    kct_guition_pongo_scene_initialize(&s);
    assert(s.phase == KCT_PONGO_READY);
    assert(flush(&s) == KCT_PONGO_TILE_ROWS);
    assert(flush(&s) == 0);
    kct_guition_pongo_scene_touch(&s, true, 20, 0);
    assert(s.phase == KCT_PONGO_SERVE);
    advance(&s, 795);
    assert(s.phase == KCT_PONGO_SERVE && s.player_y == 62.0f);
    advance(&s, 5);
    assert(s.phase == KCT_PONGO_PLAYING && s.vx < 0);
    kct_guition_pongo_scene_touch(&s, true, 20, 271);
    advance(&s, 500);
    assert(s.player_y == 242.0f);
    kct_guition_pongo_scene_touch(&s, false, 0, 0);
    assert(!s.touch_pressed && s.target_y == 242.0f);
}

static void test_bounces(void)
{
    kct_guition_pongo_scene s;
    start(&s);
    s.ball_x = 29.0f;
    s.ball_y = s.player_y;
    s.vx = -300.0f;
    s.vy = 0.0f;
    advance(&s, 5);
    assert(s.vx > 300.0f && s.ball_x >= 28.0f);
    assert(kct_guition_pongo_scene_take_sound(&s) == KCT_PONGO_SOUND_PADDLE);
    assert(kct_guition_pongo_scene_take_sound(&s) == KCT_PONGO_SOUND_NONE);
    s.ball_x = 451.0f;
    s.ball_y = s.cpu_y;
    s.vx = 300.0f;
    s.vy = 0.0f;
    advance(&s, 5);
    assert(s.vx < -300.0f && s.ball_x <= 452.0f);
    assert(kct_guition_pongo_scene_take_sound(&s) == KCT_PONGO_SOUND_PADDLE);
    s.ball_x = 200.0f;
    s.ball_y = 44.5f;
    s.vx = 190.0f;
    s.vy = -220.0f;
    advance(&s, 5);
    assert(s.vy > 0 && s.ball_y >= 44.0f);
    assert(kct_guition_pongo_scene_take_sound(&s) == KCT_PONGO_SOUND_WALL);
    s.ball_y = 259.5f;
    s.vy = 220.0f;
    advance(&s, 5);
    assert(s.vy < 0 && s.ball_y <= 260.0f);
    assert(kct_guition_pongo_scene_take_sound(&s) == KCT_PONGO_SOUND_WALL);
    // A ball that has already missed the paddle cannot bounce off its back.
    s.ball_x = 20.0f;
    s.ball_y = s.player_y;
    s.vx = -190.0f;
    s.vy = 0.0f;
    advance(&s, 5);
    assert(s.vx < 0);
    assert(kct_guition_pongo_scene_take_sound(&s) == KCT_PONGO_SOUND_NONE);
}

static void test_scoring_and_restart(void)
{
    assert(KCT_PONGO_WIN_SCORE == 5);
    kct_guition_pongo_scene s;
    start(&s);

    for(unsigned point = 1; point <= KCT_PONGO_WIN_SCORE; ++point)
    {
        s.ball_x = 483.5f;
        s.vx = 190.0f;
        advance(&s, 5);
        assert(s.player_score == point);
        assert(kct_guition_pongo_scene_take_sound(&s) ==
            (point == KCT_PONGO_WIN_SCORE ? KCT_PONGO_SOUND_WIN : KCT_PONGO_SOUND_SCORE));

        if(point < KCT_PONGO_WIN_SCORE)
        {
            assert(s.phase == KCT_PONGO_SERVE);
            advance(&s, 800);
        }
    }

    assert(s.phase == KCT_PONGO_FINISHED && s.player_score == 5);
    advance(&s, 800);
    assert(s.phase == KCT_PONGO_FINISHED && s.player_score == 5);
    kct_guition_pongo_scene_touch(&s, true, 20, 150);
    assert(s.phase == KCT_PONGO_FINISHED); // Held finger is not a new tap.
    kct_guition_pongo_scene_touch(&s, false, 0, 0);
    kct_guition_pongo_scene_touch(&s, true, 20, 150);
    assert(s.phase == KCT_PONGO_SERVE && s.player_score == 0 && s.cpu_score == 0);

    for(unsigned point = 1; point <= 5; ++point)
    {
        advance(&s, 800);
        s.ball_x = -3.5f;
        s.vx = -190.0f;
        advance(&s, 5);
        assert(s.cpu_score == point);

        if(point < 5)
        {
            assert(s.phase == KCT_PONGO_SERVE && s.serve_direction == -1);
            assert(kct_guition_pongo_scene_take_sound(&s) == KCT_PONGO_SOUND_SCORE);
        }
        else
        {
            assert(s.phase == KCT_PONGO_FINISHED);
            assert(kct_guition_pongo_scene_take_sound(&s) == KCT_PONGO_SOUND_LOSS);
        }
    }
    advance(&s, 800);
    assert(s.phase == KCT_PONGO_FINISHED && s.cpu_score == 5);
}

static void test_timing_and_invalid_rectangles(void)
{
    kct_guition_pongo_scene a, b;
    start(&a);
    b = a;
    kct_guition_pongo_scene_advance(&a, 16000);
    kct_guition_pongo_scene_advance(&a, 4000);
    advance(&b, 20);
    assert(a.ball_x == b.ball_x && a.ball_y == b.ball_y);
    b = a;
    kct_guition_pongo_scene_advance(&a, UINT64_MAX);
    advance(&b, 100);
    assert(a.ball_x == b.ball_x && a.ball_y == b.ball_y);
    const kct_guition_pongo_rectangle r = {0, 0, 32, 16};
    const kct_guition_pongo_rectangle invalid = {-1, 0, 32, 16};
    assert(!kct_guition_pongo_scene_render(&a, &r, tile, 511));
    assert(!kct_guition_pongo_scene_render(&a, &invalid, tile, KCT_PONGO_BUFFER_PIXELS));
    assert(!kct_guition_pongo_scene_render(&a, NULL, tile, KCT_PONGO_BUFFER_PIXELS));
}

static void test_long_game_and_dirty_rendering(void)
{
    kct_guition_pongo_scene s;
    kct_guition_pongo_scene_initialize(&s);
    check_render(&s);
    kct_guition_pongo_scene_touch(&s, true, 20, 152);
    check_render(&s);
    unsigned completed = 0;

    for(unsigned i = 0; i < 12000; ++i)
    {
        if(s.phase == KCT_PONGO_FINISHED)
        {
            ++completed;
            kct_guition_pongo_scene_touch(&s, false, 0, 0);
            kct_guition_pongo_scene_touch(&s, true, 20, 152);
        }
        else
        {
            unsigned y = (unsigned)(62 + (i * 13u % 181u));
            kct_guition_pongo_scene_touch(&s, true, 20, (uint16_t)y);
        }

        kct_guition_pongo_scene_advance(&s, 16667);
        assert(isfinite(s.ball_x) && isfinite(s.ball_y));
        assert(s.ball_y >= 44.0f && s.ball_y <= 260.0f);
        assert(s.player_y >= 62.0f && s.player_y <= 242.0f);
        assert(s.cpu_y >= 62.0f && s.cpu_y <= 242.0f);
        assert(s.player_score <= KCT_PONGO_WIN_SCORE && s.cpu_score <= KCT_PONGO_WIN_SCORE);

        if(i % 11 == 0 || s.phase != KCT_PONGO_PLAYING)
        {
            check_render(&s);
        }
        else
        {
            flush(&s);
        }
    }

    assert(completed > 0);
    check_render(&s);
}

static void test_mute_button(void)
{
    kct_guition_pongo_scene s;
    kct_guition_pongo_scene_initialize(&s);
    check_render(&s);
    const float target = s.target_y;
    const uint16_t x = KCT_PONGO_MUTE_X + 10, y = KCT_PONGO_MUTE_Y + 10;
    kct_guition_pongo_scene_touch(&s, true, x, y);
    assert(s.muted && s.phase == KCT_PONGO_READY && s.target_y == target);
    assert(s.dirty_tiles[0][KCT_PONGO_MUTE_X / KCT_PONGO_TILE_WIDTH]);
    check_render(&s);
    kct_guition_pongo_scene_touch(&s, true, x, y);
    kct_guition_pongo_scene_touch(&s, true, 20, 200);
    assert(s.muted && s.phase == KCT_PONGO_READY && s.target_y == target);
    kct_guition_pongo_scene_touch(&s, false, 0, 0);
    kct_guition_pongo_scene_touch(&s, true, 20, 150);
    assert(s.phase == KCT_PONGO_SERVE && s.muted);
    advance(&s, 800);
    s.ball_y = 44.5f;
    s.vy = -220.0f;
    advance(&s, 5);
    assert(kct_guition_pongo_scene_take_sound(&s) == KCT_PONGO_SOUND_NONE);
    // Sliding from the court into the button must not toggle mute.
    kct_guition_pongo_scene_touch(&s, true, x, y);
    assert(s.muted);
    kct_guition_pongo_scene_touch(&s, false, 0, 0);
    kct_guition_pongo_scene_touch(&s, true, x, y);
    assert(!s.muted && s.phase == KCT_PONGO_PLAYING);
    s.ball_y = 259.5f;
    s.vy = 220.0f;
    advance(&s, 5);
    assert(s.pending_sound == KCT_PONGO_SOUND_WALL);
    kct_guition_pongo_scene_touch(&s, false, 0, 0);
    kct_guition_pongo_scene_touch(&s, true, x, y);
    assert(s.muted && kct_guition_pongo_scene_take_sound(&s) == KCT_PONGO_SOUND_NONE);
    s.phase = KCT_PONGO_FINISHED;
    kct_guition_pongo_scene_touch(&s, false, 0, 0);
    kct_guition_pongo_scene_touch(&s, true, 20, 150);
    assert(s.phase == KCT_PONGO_SERVE && s.muted);
    kct_guition_pongo_scene_set_audio_available(&s, false);
    kct_guition_pongo_scene_touch(&s, false, 0, 0);
    kct_guition_pongo_scene_touch(&s, true, x, y);
    assert(s.muted && !s.audio_available && s.phase == KCT_PONGO_SERVE);
    check_render(&s);
}

static void test_audio_pcm(void)
{
    static int16_t pcm[KCT_PONGO_AUDIO_MAX_FRAMES * 2 + 2];
    const unsigned duration_ms[] = {0, 25, 35, 75, 100, 100};
    assert(kct_guition_pongo_sound_render(KCT_PONGO_SOUND_NONE, pcm, KCT_PONGO_AUDIO_MAX_FRAMES) == 0);
    assert(kct_guition_pongo_sound_render(KCT_PONGO_SOUND_WIN, NULL, KCT_PONGO_AUDIO_MAX_FRAMES) == 0);
    assert(kct_guition_pongo_sound_render(KCT_PONGO_SOUND_WIN, pcm, 1) == 0);

    for(int event = KCT_PONGO_SOUND_WALL; event <= KCT_PONGO_SOUND_LOSS; ++event)
    {
        for(size_t i = 0; i < sizeof(pcm) / sizeof(pcm[0]); ++i)
        {
            pcm[i] = 12345;
        }

        size_t frames = kct_guition_pongo_sound_render((kct_guition_pongo_sound)event, pcm, KCT_PONGO_AUDIO_MAX_FRAMES);
        assert(frames == KCT_PONGO_AUDIO_RATE * duration_ms[event] / 1000u);
        assert(pcm[0] == 0 && pcm[2 * frames - 1] == 0 && pcm[2 * frames] == 12345);
        bool positive = false, negative = false;

        for(size_t i = 0; i < frames; ++i)
        {
            assert(pcm[2 * i] == pcm[2 * i + 1]);
            assert(pcm[2 * i] >= -4000 && pcm[2 * i] <= 4000);
            positive |= pcm[2 * i] > 100;
            negative |= pcm[2 * i] < -100;
        }

        assert(positive && negative);
    }
}

int main(void)
{
    test_touch_and_serve();
    test_bounces();
    test_scoring_and_restart();
    test_timing_and_invalid_rectangles();
    test_long_game_and_dirty_rendering();
    test_mute_button();
    test_audio_pcm();
    puts("Pongo: all seven native test groups passed.");

    return 0;
}

// End of file.
