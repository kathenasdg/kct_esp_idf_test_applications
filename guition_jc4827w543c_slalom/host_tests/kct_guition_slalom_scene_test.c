///
/// @file kct_guition_slalom_scene_test.c
///
/// @brief Test slalom courses, steering, falls, timing, rendering and audio.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kct_guition_slalom_scene.h"
#include "kct_guition_slalom_sound.h"

typedef kct_guition_slalom_scene game;
typedef kct_guition_slalom_rectangle rect;

static void tap(game *s, int x, int y)
{
    kct_guition_slalom_contact p = {(uint16_t)x, (uint16_t)y, 1};
    kct_guition_slalom_scene_touch_report(s, &p, 1);
    kct_guition_slalom_scene_touch_report(s, NULL, 0);
}

static void start(game *s)
{
    kct_guition_slalom_scene_initialize(s);
    tap(s, 240, 150);
    assert(s->phase == KCT_SLALOM_PLAYING);
}

static void tick(game *s, unsigned ticks)
{
    kct_guition_slalom_scene_advance(s, (uint64_t)ticks * KCT_SLALOM_STEP_US);
}

static void steer(game *s, int value)
{
    kct_guition_slalom_contact p = {(uint16_t)(240 + value), 254, 3};
    kct_guition_slalom_scene_touch_report(s, &p, 1);
}

static void test_steering(void)
{
    game s;
    start(&s);
    assert(s.slider == 0 && s.skier_x_milli == 240000);
    tap(&s, 400, 180);
    assert(s.slider == 0);
    steer(&s, -128);
    tick(&s, 20);
    assert(s.skier_x_milli == 180000);
    steer(&s, 128);
    tick(&s, 20);
    assert(s.skier_x_milli == 240000);
    kct_guition_slalom_scene_touch_report(&s, NULL, 0);
    tick(&s, 20);
    assert(s.skier_x_milli == 240000 && s.slider == 0);
    steer(&s, 128);
    tick(&s, 100);
    assert(s.skier_x_milli == 442000);
    puts("PASS steering, release, screen bounds");
}

static void test_fall(void)
{
    game s;
    start(&s);
    kct_guition_slalom_scene_set_audio_available(&s, true);
    s.skier_x_milli = s.flags[0].x * 1000;
    tick(&s, s.flags[0].crossing_tick);
    assert(s.falls == 1 && s.next_flag == 1 && s.fall_ticks == KCT_SLALOM_FALL_TICKS);
    assert(kct_guition_slalom_scene_take_sound(&s) == KCT_SLALOM_SOUND_FALL);
    unsigned course = s.course_ticks, elapsed = s.elapsed_ticks;
    steer(&s, 128);
    tick(&s, KCT_SLALOM_FALL_TICKS - 1);
    assert(s.fall_ticks == 1 && s.course_ticks == course && s.elapsed_ticks == elapsed + KCT_SLALOM_FALL_TICKS - 1);
    tick(&s, 1);
    assert(s.fall_ticks == 0);
    tick(&s, 1);
    assert(s.course_ticks == course + 1);
    puts("PASS flag collision, recovery and continuous race clock");
}

static void test_timeout(void)
{
    static const unsigned limits[] = {5000, 10000, 15000, 30000};
    game s;
    start(&s);
    for(unsigned level = 1; level <= 4; ++level)
    {
        if(level > 1)
        {
            s.phase = KCT_SLALOM_LEVEL_COMPLETE;
            tap(&s, 240, 150);
        }
        assert(s.level == level && s.limit_ticks == limits[level - 1]);
        // Repeated falls stand in for a course that cannot be finished in time.
        s.fall_ticks = s.limit_ticks + 1;
        tick(&s, s.limit_ticks - 1);
        assert(s.phase == KCT_SLALOM_PLAYING);
        kct_guition_slalom_scene_advance(&s, KCT_SLALOM_STEP_US - 1);
        assert(s.phase == KCT_SLALOM_PLAYING);
        kct_guition_slalom_scene_advance(&s, 1);
        assert(s.phase == KCT_SLALOM_TIME_UP);
        tap(&s, 240, 150);
        assert(s.level == level && s.elapsed_ticks == 0 && s.phase == KCT_SLALOM_PLAYING);
    }
    puts("PASS exact four time limits and retry");
}

static void test_courses(void)
{
    game s;
    start(&s);
    static const unsigned min_gaps[] = {180, 148, 86, 64};
    static const unsigned max_gaps[] = {180, 172, 122, 100};
    unsigned cheers = 0;
    kct_guition_slalom_scene_set_audio_available(&s, true);
    for(unsigned level = 1; level <= 4; ++level)
    {
        assert(s.level == level && s.flag_count == (20u << (level - 1)));
        unsigned shortest = 1000, longest = 0;
        for(unsigned i = 1; i < s.flag_count; ++i)
        {
            unsigned gap = s.flags[i].crossing_tick - s.flags[i - 1].crossing_tick;
            assert(s.flags[i].side == -s.flags[i - 1].side);
            if(gap < shortest)
            {
                shortest = gap;
            }
            if(gap > longest)
            {
                longest = gap;
            }
        }
        assert(shortest >= min_gaps[level - 1] && longest <= max_gaps[level - 1]);
        assert(level == 1 ? shortest == longest : shortest < longest);
        // Even the longest possible course must fit within the race time.
        assert(s.finish_tick == (unsigned)s.flags[s.flag_count - 1].crossing_tick + KCT_SLALOM_FINISH_GAP_TICKS);
        assert(s.flags[0].crossing_tick + (s.flag_count - 1u) * max_gaps[level - 1] + KCT_SLALOM_FINISH_GAP_TICKS <
            s.limit_ticks);
        // Follow the indicated side using the real slider, not direct position changes.
        while(s.phase == KCT_SLALOM_PLAYING)
        {
            int command = 0;
            if(s.next_flag < s.flag_count)
            {
                const kct_guition_slalom_flag *f = &s.flags[s.next_flag];
                int target = (f->x + 22 * f->side) * 1000;
                command = (target - s.skier_x_milli) * 128 /
                    (KCT_SLALOM_STEER_PIXELS_PER_SECOND * (KCT_SLALOM_STEP_US / 1000));
            }
            if(command > 128)
            {
                command = 128;
            }
            if(command < -128)
            {
                command = -128;
            }
            steer(&s, command);
            tick(&s, 1);
            if(kct_guition_slalom_scene_take_sound(&s) == KCT_SLALOM_SOUND_CHEER)
            {
                ++cheers;
            }
        }
        assert(s.clean == s.flag_count && s.falls == 0 && s.missed == 0);
        assert(s.elapsed_ticks == s.finish_tick && s.elapsed_ticks <= s.limit_ticks);
        assert(s.phase == (level == 4 ? KCT_SLALOM_FINISHED : KCT_SLALOM_LEVEL_COMPLETE));
        kct_guition_slalom_scene_touch_report(&s, NULL, 0);
        tap(&s, 240, 150);
    }
    assert(s.level == 1 && s.phase == KCT_SLALOM_PLAYING && cheers > 0);
    puts("PASS all four courses with every flag cleared, cheering and replay");
}

static void flush_compare(game *s, uint16_t *partial, uint16_t *full, uint16_t *tile)
{
    rect r;
    while(kct_guition_slalom_scene_next_dirty(s, &r))
    {
        assert(kct_guition_slalom_scene_render(s, &r, tile, KCT_SLALOM_BUFFER_PIXELS));
        unsigned w = (unsigned)(r.x_end - r.x_start);
        for(int y = r.y_start; y < r.y_end; ++y)
        {
            memcpy(partial + y * 480 + r.x_start, tile + (y - r.y_start) * w, w * sizeof(uint16_t));
        }
        kct_guition_slalom_scene_clear_dirty(s, &r);
    }
    rect screen = {0, 0, 480, 272};
    assert(kct_guition_slalom_scene_render(s, &screen, full, 480u * 272u));
    assert(memcmp(partial, full, 480u * 272u * sizeof(uint16_t)) == 0);
}

static void test_rendering(void)
{
    game s;
    uint16_t *partial = calloc(480u * 272u, sizeof(uint16_t));
    uint16_t *full = calloc(480u * 272u, sizeof(uint16_t));
    uint16_t *tile = calloc(KCT_SLALOM_BUFFER_PIXELS, sizeof(uint16_t));
    assert(partial && full && tile);
    kct_guition_slalom_scene_initialize(&s);
    flush_compare(&s, partial, full, tile);
    tap(&s, 240, 150);
    flush_compare(&s, partial, full, tile);
    for(unsigned i = 0; i < 4600; ++i)
    {
        if(i % 50u == 0)
        {
            steer(&s, (i / 50u) % 2u ? -76 : 76);
        }
        tick(&s, 1);
        if(i % 5u == 0)
        {
            flush_compare(&s, partial, full, tile);
        }
    }
    flush_compare(&s, partial, full, tile);
    rect bad = {-1, 0, 1, 1};
    assert(!kct_guition_slalom_scene_render(&s, &bad, tile, KCT_SLALOM_BUFFER_PIXELS));
    free(tile);
    free(full);
    free(partial);
    puts("PASS incremental and complete rendering match");
}

static void test_finish_line(void)
{
    game s;
    start(&s);
    kct_guition_slalom_scene_set_audio_available(&s, true);
    // Start just before the last flag and deliberately hit it.
    s.next_flag = s.flag_count - 1;
    s.course_ticks = s.flags[s.next_flag].crossing_tick - 1u;
    s.elapsed_ticks = s.course_ticks;
    s.skier_x_milli = s.flags[s.next_flag].x * 1000;
    uint16_t *partial = calloc(480u * 272u, sizeof(uint16_t));
    uint16_t *full = calloc(480u * 272u, sizeof(uint16_t));
    uint16_t *tile = calloc(KCT_SLALOM_BUFFER_PIXELS, sizeof(uint16_t));
    assert(partial && full && tile);
    flush_compare(&s, partial, full, tile);
    tick(&s, 1);
    assert(s.next_flag == s.flag_count && s.phase == KCT_SLALOM_PLAYING);
    assert(s.fall_ticks == KCT_SLALOM_FALL_TICKS);
    assert(kct_guition_slalom_scene_take_sound(&s) == KCT_SLALOM_SOUND_FALL);
    flush_compare(&s, partial, full, tile);
    const unsigned last_flag = s.course_ticks;
    tick(&s, KCT_SLALOM_FALL_TICKS);
    assert(s.course_ticks == last_flag && s.fall_ticks == 0);
    assert(s.phase == KCT_SLALOM_PLAYING);
    flush_compare(&s, partial, full, tile);
    while(s.course_ticks < s.finish_tick - 1u)
    {
        tick(&s, 1);
        assert(s.phase == KCT_SLALOM_PLAYING);
        flush_compare(&s, partial, full, tile);
    }
    // The final line is already visible before completion.
    assert(full[KCT_SLALOM_SKIER_Y * 480u + 48u] == 0x0000);
    assert(kct_guition_slalom_scene_take_sound(&s) == KCT_SLALOM_SOUND_NONE);
    game timeout = s;
    timeout.course_ticks--;
    timeout.elapsed_ticks = timeout.limit_ticks - 1u;
    tick(&timeout, 1);
    assert(timeout.phase == KCT_SLALOM_TIME_UP);
    // Crossing the line on the last allowed tick counts as finishing.
    s.elapsed_ticks = s.limit_ticks - 1u;
    tick(&s, 1);
    assert(s.phase == KCT_SLALOM_LEVEL_COMPLETE && s.course_ticks == s.finish_tick);
    assert(kct_guition_slalom_scene_take_sound(&s) == KCT_SLALOM_SOUND_FINISH);
    flush_compare(&s, partial, full, tile);
    assert(full[KCT_SLALOM_SKIER_Y * 480u + 48u] == 0xffff);
    assert(full[KCT_SLALOM_SKIER_Y * 480u + 56u] == 0x0000);
    free(tile);
    free(full);
    free(partial);
    puts("PASS visible finish line, final fall recovery and finish deadline");
}

static void test_error_limit(void)
{
    static const unsigned failure_limits[] = {4, 8, 16, 32};
    game base;
    start(&base);
    kct_guition_slalom_scene_set_audio_available(&base, true);
    uint16_t *partial = calloc(480u * 272u, sizeof(uint16_t));
    uint16_t *full = calloc(480u * 272u, sizeof(uint16_t));
    uint16_t *tile = calloc(KCT_SLALOM_BUFFER_PIXELS, sizeof(uint16_t));
    assert(partial && full && tile);
    for(unsigned level = 1; level <= KCT_SLALOM_LEVELS; ++level)
    {
        assert(base.level == level);
        const unsigned failure_limit = failure_limits[level - 1];
        game passed = base;
        // Test below, at and above the limit, with misses, falls and both.
        for(unsigned variant = 0; variant < 5; ++variant)
        {
            game s = base;
            const unsigned errors =
                variant == 0 ? failure_limit - 1 : (variant == 4 ? failure_limit + 1 : failure_limit);
            unsigned expected_missed = 0, expected_falls = 0;
            for(unsigned i = 0; i < s.flag_count; ++i)
            {
                const kct_guition_slalom_flag *f = &s.flags[i];
                int offset = 22 * f->side;
                if(i < errors)
                {
                    if(variant == 1 || (variant != 2 && i % 2 == 0))
                    {
                        offset = -offset;
                        ++expected_missed;
                    }
                    else
                    {
                        offset = 0;
                        ++expected_falls;
                    }
                }
                s.skier_x_milli = (f->x + offset) * 1000;
                tick(&s, f->crossing_tick - s.course_ticks);
                assert(s.phase == KCT_SLALOM_PLAYING);
                assert(s.next_flag == i + 1);
                assert(s.missed == expected_missed && s.falls == expected_falls);
                assert(s.clean + s.missed + s.falls == s.next_flag);
                if(s.fall_ticks)
                {
                    tick(&s, s.fall_ticks);
                }
                kct_guition_slalom_scene_take_sound(&s);
            }
            tick(&s, s.finish_tick - s.course_ticks - 1u);
            assert(s.phase == KCT_SLALOM_PLAYING);
            assert(s.clean == s.flag_count - errors);
            assert(s.missed + s.falls == errors);
            if(variant == 3)
            {
                memset(partial, 0, 480u * 272u * sizeof(uint16_t));
                memset(s.dirty_tiles, 1, sizeof(s.dirty_tiles));
                flush_compare(&s, partial, full, tile);
            }
            tick(&s, 1);
            assert(s.course_ticks == s.finish_tick && s.elapsed_ticks <= s.limit_ticks);
            if(variant == 0)
            {
                assert(s.phase == (level == KCT_SLALOM_LEVELS ? KCT_SLALOM_FINISHED : KCT_SLALOM_LEVEL_COMPLETE));
                assert(kct_guition_slalom_scene_take_sound(&s) == KCT_SLALOM_SOUND_FINISH);
                passed = s;
            }
            else
            {
                assert(s.phase == KCT_SLALOM_TOO_MANY_ERRORS);
                assert(kct_guition_slalom_scene_take_sound(&s) == KCT_SLALOM_SOUND_NONE);
                if(variant == 3)
                {
                    flush_compare(&s, partial, full, tile);
                    assert(full[KCT_SLALOM_SKIER_Y * 480u + 48u] == 0xffff);
                }
                tap(&s, 240, 150);
                assert(s.level == level && s.phase == KCT_SLALOM_PLAYING);
                assert(s.next_flag == 0 && s.clean == 0 && s.missed == 0 && s.falls == 0);
                assert(s.elapsed_ticks == 0 && s.course_ticks == 0);
                if(variant == 3)
                {
                    flush_compare(&s, partial, full, tile);
                }
            }
        }
        base = passed;
        tap(&base, 240, 150);
    }
    assert(base.level == 1 && base.phase == KCT_SLALOM_PLAYING);
    free(tile);
    free(full);
    free(partial);
    puts("PASS error limits for all four levels, finish results and retry");
}

static void test_audio(void)
{
    game s;
    start(&s);
    kct_guition_slalom_scene_set_audio_available(&s, true);
    tap(&s, 430, 16);
    assert(s.muted);
    steer(&s, 100);
    tick(&s, 1);
    assert(kct_guition_slalom_scene_take_sound(&s) == KCT_SLALOM_SOUND_NONE);
    kct_guition_slalom_scene_touch_report(&s, NULL, 0);
    tap(&s, 430, 16);
    assert(!s.muted);
    int16_t *pcm = malloc(KCT_SLALOM_AUDIO_MAX_FRAMES * 2u * sizeof(int16_t));
    assert(pcm);
    for(int sound = KCT_SLALOM_SOUND_TURN; sound <= KCT_SLALOM_SOUND_FINISH; ++sound)
    {
        assert(kct_guition_slalom_sound_render((kct_guition_slalom_sound)sound, pcm, 1) == 0);
        size_t frames =
            kct_guition_slalom_sound_render((kct_guition_slalom_sound)sound, pcm, KCT_SLALOM_AUDIO_MAX_FRAMES);
        assert(frames > 0 && frames <= KCT_SLALOM_AUDIO_MAX_FRAMES);
        assert(pcm[0] == 0 && pcm[(frames - 1) * 2] == 0);
        bool nonzero = false;
        int peak = 0;
        for(size_t i = 0; i < frames; ++i)
        {
            assert(pcm[2 * i] == pcm[2 * i + 1]);
            assert(abs(pcm[2 * i]) < 12000);
            nonzero |= pcm[2 * i] != 0;
            if(abs(pcm[2 * i]) > peak)
            {
                peak = abs(pcm[2 * i]);
            }
        }
        assert(nonzero);
        if(sound == KCT_SLALOM_SOUND_TURN)
        {
            assert(peak <= 1200);
        }
    }
    free(pcm);
    puts("PASS mute, stereo samples, fade and capacity checks");
}

static void test_snapshot_handoff(void)
{
    game live, snapshot;
    start(&live);
    uint16_t *partial = calloc(480u * 272u, sizeof(uint16_t));
    uint16_t *full = calloc(480u * 272u, sizeof(uint16_t));
    uint16_t *tile = calloc(KCT_SLALOM_BUFFER_PIXELS, sizeof(uint16_t));
    assert(partial && full && tile);
    kct_guition_slalom_scene_snapshot(&live, &snapshot);
    flush_compare(&snapshot, partial, full, tile);
    rect dirty;
    assert(!kct_guition_slalom_scene_next_dirty(&live, &dirty));
    for(unsigned frame = 0; frame < 400; ++frame)
    {
        steer(&live, frame % 20 < 10 ? 128 : -128);
        tick(&live, 3);
        kct_guition_slalom_scene_snapshot(&live, &snapshot);
        const int old_position = snapshot.skier_x_milli;
        // The live game continues while the renderer still owns the old snapshot.
        tick(&live, 4 + frame % 7);
        assert(snapshot.skier_x_milli == old_position);
        flush_compare(&snapshot, partial, full, tile);
        // Clearing the renderer's mask must not discard new live updates.
        kct_guition_slalom_scene_snapshot(&live, &snapshot);
        flush_compare(&snapshot, partial, full, tile);
        if(live.phase != KCT_SLALOM_PLAYING)
        {
            tap(&live, 240, 150);
        }
    }
    free(tile);
    free(full);
    free(partial);
    puts("PASS snapshot isolation, accumulated dirty tiles and delayed rendering");
}

static void test_five_ms_physics(void)
{
    game s;
    start(&s);
    steer(&s, 128);
    kct_guition_slalom_scene_advance(&s, 4999);
    assert(s.skier_x_milli == 240000 && s.elapsed_ticks == 0);
    kct_guition_slalom_scene_advance(&s, 1);
    assert(s.skier_x_milli == 243000 && s.elapsed_ticks == 1);
    steer(&s, -128);
    tick(&s, 1);
    assert(s.skier_x_milli == 240000);
    kct_guition_slalom_scene_touch_report(&s, NULL, 0);
    tick(&s, 1);
    assert(s.skier_x_milli == 240000 && s.slider == 0);
    puts("PASS 5 ms physics, direction reversal and immediate release");
}

int main(void)
{
    test_steering();
    test_fall();
    test_timeout();
    test_courses();
    test_rendering();
    test_finish_line();
    test_audio();
    test_error_limit();
    test_snapshot_handoff();
    test_five_ms_physics();
    puts("All ten Slalom test groups passed.");
    return 0;
}

// End of file.
