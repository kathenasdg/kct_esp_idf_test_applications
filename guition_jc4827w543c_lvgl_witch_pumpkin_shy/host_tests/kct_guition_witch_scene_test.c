///
/// @file kct_guition_witch_scene_test.c
///
/// @brief Native regression tests for Witch Pumpkin Shy mechanics, touch and rendering.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kct_guition_witch_scene.h"
#include "kct_guition_witch_sound.h"

static void kct_unit_test_check(bool condition, const char *description)
{
    if(!condition)
    {
        fprintf(stderr, "FAIL: %s\n", description);
        exit(EXIT_FAILURE);
    }
}

static void kct_guition_witch_aim(kct_guition_witch_scene *scene, int x, int y, uint64_t now)
{
    kct_guition_witch_scene_touch(scene, true, (uint16_t)x, (uint16_t)y, now);
    kct_guition_witch_scene_touch(scene, false, 0u, 0u, now + 1000u);
}

static void kct_guition_witch_hold(kct_guition_witch_scene *scene, uint64_t now, uint64_t duration)
{
    kct_guition_witch_scene_touch(scene, true, 410u, 250u, now);
    kct_unit_test_check(scene->phase == KCT_WITCH_CHARGING, "begin charging");
    kct_guition_witch_scene_touch(scene, false, 0u, 0u, now + duration);
    kct_unit_test_check(scene->phase == KCT_WITCH_FLIGHT, "release launches once");
}

static int kct_guition_witch_target_x_at(uint64_t now, unsigned int index)
{
    const uint64_t half_period = 800000u;
    const int amplitude = 12;
    const uint64_t phase = (now + (uint64_t)index * 170000u) % (2u * half_period);
    int offset = 0;
    if(phase < half_period)
    {
        offset = -amplitude + (int)(phase * (uint64_t)(2 * amplitude) / half_period);
    }
    else
    {
        offset = amplitude - (int)((phase - half_period) * (uint64_t)(2 * amplitude) / half_period);
    }

    return KCT_WITCH_TARGET_FIRST_X + (int)index * KCT_WITCH_TARGET_SPACING + offset;
}

static void kct_guition_witch_test_touch_power(void)
{
    kct_guition_witch_scene scene;
    kct_guition_witch_scene_initialize(&scene, 0u);
    const int default_aim_x = scene.aim_x;
    const int default_aim_y = scene.aim_y;
    kct_guition_witch_aim(&scene, 10, 10, 1000u);
    kct_unit_test_check(scene.aim_x == default_aim_x && scene.aim_y == default_aim_y, "ignore unrelated touch");
    kct_guition_witch_scene_touch(&scene, true, 210u, 158u, 3000u);
    kct_unit_test_check(scene.aim_x < 0 && scene.aim_y < 0, "aim left");
    kct_guition_witch_scene_touch(&scene, true, 270u, 158u, 4000u);
    kct_unit_test_check(scene.aim_x > 0, "drag aim right");
    kct_guition_witch_scene_touch(&scene, false, 0u, 0u, 5000u);
    kct_guition_witch_scene_touch(&scene, true, 410u, 250u, 10000u);
    kct_guition_witch_scene_advance(&scene, 510000u);
    kct_unit_test_check(scene.power == 50u, "power rises to 50 percent");
    kct_guition_witch_scene_touch(&scene, true, 410u, 250u, 1010000u);
    kct_unit_test_check(scene.power == 100u, "held touch does not restart charge");
    kct_guition_witch_scene_advance(&scene, 1510000u);
    kct_unit_test_check(scene.power == 50u, "power falls to 50 percent");
    kct_guition_witch_scene_advance(&scene, 2010000u);
    kct_unit_test_check(scene.power == 0u, "power cycles");
    kct_guition_witch_scene_touch(&scene, false, 0u, 0u, 2810000u);
    kct_unit_test_check(scene.power == 80u && scene.phase == KCT_WITCH_FLIGHT, "release samples actual timer");
    kct_unit_test_check(scene.target_x > 240, "right aim determines trajectory");
    kct_guition_witch_scene_touch(&scene, false, 0u, 0u, 2820000u);
    kct_unit_test_check(scene.attempts == 0u, "attempt not counted until crossing");
}

/// @brief Aim freely towards the current centre of one moving pumpkin.
static void kct_guition_witch_aim_target(kct_guition_witch_scene *scene, unsigned int index, uint64_t now)
{
    kct_guition_witch_scene_advance(scene, now);
    const int dx = kct_guition_witch_target_x_at(now, index) - KCT_WITCH_BOLT_X;
    const int dy = KCT_WITCH_TARGET_Y - KCT_WITCH_BOLT_Y;
    int length = 1;
    while(length * length < dx * dx + dy * dy)
    {
        length++;
    }

    kct_guition_witch_aim(scene, KCT_WITCH_BOLT_X + dx * 90 / length, KCT_WITCH_BOLT_Y + dy * 90 / length, now);
}

static void kct_guition_witch_test_outcomes(void)
{
    kct_guition_witch_scene scene;
    kct_guition_witch_scene_initialize(&scene, 0u);
    kct_guition_witch_hold(&scene, 1000u, 100000u);
    kct_guition_witch_scene_advance(&scene, 2000000u);
    kct_unit_test_check(scene.outcome == KCT_WITCH_SHORT && scene.score == 0u, "short spell");

    kct_guition_witch_scene_initialize(&scene, 0u);
    kct_guition_witch_aim(&scene, 380, 140, 1000u);
    kct_guition_witch_hold(&scene, 10000u, 1000000u);
    kct_guition_witch_scene_advance(&scene, 2000000u);
    kct_unit_test_check(scene.outcome == KCT_WITCH_MISS && scene.score == 0u, "free aim can still miss completely");

    kct_guition_witch_scene_initialize(&scene, 0u);
    kct_guition_witch_aim_target(&scene, 3u, 1000u);
    kct_guition_witch_hold(&scene, 10000u, 350000u);
    kct_guition_witch_scene_advance(&scene, 2000000u);
    kct_unit_test_check(scene.outcome == KCT_WITCH_WEAK && !scene.destroyed[3], "weak contact leaves pumpkin standing");

    kct_guition_witch_scene_initialize(&scene, 0u);
    const int first_position = scene.target_positions[0];
    kct_guition_witch_scene_advance(&scene, 400000u);
    kct_unit_test_check(scene.target_positions[0] != first_position, "pumpkins move over time");

    // Every one of the eight targets must be reachable by a full-power spell.
    for(unsigned int index = 0u; index < KCT_WITCH_TARGETS; index++)
    {
        kct_guition_witch_scene_initialize(&scene, 0u);
        kct_guition_witch_aim_target(&scene, index, 1000u);
        kct_guition_witch_hold(&scene, 10000u, 1000000u);
        kct_guition_witch_scene_advance(&scene, 2000000u);
        kct_unit_test_check(scene.outcome == KCT_WITCH_HIT && scene.score == 1u && scene.destroyed[index],
            "aim can hit each pumpkin");
        for(unsigned int other = 0u; other < KCT_WITCH_TARGETS; other++)
        {
            kct_unit_test_check(scene.destroyed[other] == (other == index), "one pumpkin per shot");
        }
    }
}

/// @brief Complete three spells and verify replay.
static void kct_guition_witch_test_round(void)
{
    kct_guition_witch_scene scene;
    uint64_t now = 100000u;
    kct_guition_witch_scene_initialize(&scene, now);

    const unsigned int targets[] = {0u, 0u, 7u};

    for(unsigned int shot = 0u; shot < KCT_WITCH_SHOTS; shot++)
    {
        kct_unit_test_check(scene.phase == KCT_WITCH_READY, "ready for next spell");
        kct_guition_witch_aim_target(&scene, targets[shot], now + 1000u);

        now += 10000u;
        kct_guition_witch_scene_touch(&scene, true, 410u, 250u, now);

        for(unsigned int step = 1u; step <= 20u; step++)
        {
            kct_guition_witch_scene_advance(&scene, now + step * 50000u);
        }

        now += 1000000u;
        kct_guition_witch_scene_touch(&scene, false, 0u, 0u, now);

        const uint64_t launch = now;

        while(scene.phase == KCT_WITCH_FLIGHT)
        {
            now += 16667u;
            kct_unit_test_check(now - launch < 1500000u, "flight terminates");
            kct_guition_witch_scene_advance(&scene, now);
        }

        kct_unit_test_check(scene.phase == KCT_WITCH_RESULT && scene.attempts == shot + 1u,
            "exactly one attempt recorded");
        kct_unit_test_check(scene.outcome == (shot == 1u ? KCT_WITCH_MISS : KCT_WITCH_HIT),
            "destroyed pumpkin cannot be scored twice");
        // Exercise every part of the fall animation and ignore presses during the result.
        kct_guition_witch_scene_touch(&scene, true, 410u, 250u, now + 1000u);
        for(unsigned int step = 1u; step <= 26u; step++)
        {
            kct_guition_witch_scene_advance(&scene, now + step * 50000u);
        }

        now += 1300000u;
        kct_guition_witch_scene_touch(&scene, true, 410u, 250u, now + 1000u);
        kct_unit_test_check(scene.phase != KCT_WITCH_CHARGING, "held touch cannot fire again");
        now += 2000u;
        kct_guition_witch_scene_touch(&scene, false, 0u, 0u, now);
    }

    kct_unit_test_check(scene.phase == KCT_WITCH_FINISHED && scene.attempts == 3u && scene.score == 2u &&
            scene.destroyed[0] && scene.destroyed[7],
        "three-spell round ends");
    kct_guition_witch_scene_advance(&scene, now + 5000000u);
    kct_unit_test_check(scene.attempts == 3u, "no fourth attempt");
    now += 5000000u;
    kct_guition_witch_scene_touch(&scene, true, 410u, 250u, now + 1000u);

    kct_unit_test_check(scene.phase == KCT_WITCH_READY && scene.attempts == 0u && scene.score == 0u,
        "replay clears score and attempts");

    for(unsigned int index = 0u; index < KCT_WITCH_TARGETS; index++)
    {
        kct_unit_test_check(!scene.destroyed[index], "replay restores all pumpkins");
    }

    kct_guition_witch_scene_touch(&scene, false, 0u, 0u, now + 2000u);
    kct_unit_test_check(scene.phase == KCT_WITCH_READY, "replay release does not cast");
    kct_unit_test_check(scene.cast_events == 3u && scene.hit_events == 2u,
        "replay preserves audio event sequence numbers");
}

/// @brief Three different targets yield a perfect round.
static void kct_guition_witch_test_perfect_round(void)
{
    kct_guition_witch_scene scene;
    uint64_t now = 0u;
    kct_guition_witch_scene_initialize(&scene, now);
    for(unsigned int index = 0u; index < KCT_WITCH_SHOTS; index++)
    {
        kct_guition_witch_aim_target(&scene, index + 2u, now + 1000u);
        kct_guition_witch_hold(&scene, now + 10000u, 1000000u);
        now += 2000000u;
        kct_guition_witch_scene_advance(&scene, now);
        kct_unit_test_check(scene.outcome == KCT_WITCH_HIT, "perfect round hit");
        now += 1200000u;
        kct_guition_witch_scene_advance(&scene, now);
    }

    kct_unit_test_check(scene.phase == KCT_WITCH_FINISHED && scene.score == 3u, "perfect score three of three");
}

static void kct_guition_witch_test_explosion(void)
{
    kct_guition_witch_scene scene;
    kct_guition_witch_scene_initialize(&scene, 0u);
    kct_guition_witch_aim_target(&scene, 3u, 1000u);
    kct_guition_witch_scene_touch(&scene, true, 410u, 250u, 10000u);
    kct_guition_witch_scene_advance(&scene, 510000u);
    kct_unit_test_check(kct_guition_witch_charge_rising(&scene), "rising charge");
    kct_guition_witch_scene_advance(&scene, 1510000u);
    kct_unit_test_check(!kct_guition_witch_charge_rising(&scene), "falling charge silent");
    kct_guition_witch_scene_touch(&scene, false, 0u, 0u, 3010000u);
    kct_unit_test_check(scene.cast_events == 1u, "one cast event");
    kct_guition_witch_scene_advance(&scene, 4000000u);
    kct_unit_test_check(scene.hit_events == 1u && scene.destroyed[3], "hit destroys target");
    for(int i = 0; i < 6; ++i)
    {
        kct_guition_witch_scene_advance(&scene, 4000000u + (uint64_t)i * 100000u);
        kct_unit_test_check(kct_guition_witch_explosion_frame(&scene) == i, "explosion frame");
    }
    kct_guition_witch_scene_advance(&scene, 4600000u);
    kct_unit_test_check(kct_guition_witch_explosion_frame(&scene) == -1 && scene.destroyed[3],
        "explosion ends; pumpkin remains destroyed");
}

static unsigned pcm_peak(const int16_t *pcm, size_t frames)
{
    unsigned peak = 0;
    for(size_t i = 0; i < frames; i++)
    {
        kct_unit_test_check(pcm[i * 2] == pcm[i * 2 + 1], "stereo frames agree");
        const unsigned v = (unsigned)abs((int)pcm[i * 2]);
        if(v > peak)
            peak = v;
    }
    kct_unit_test_check(peak <= 28000u, "bounded PCM level");
    return peak;
}

static unsigned zero_crossings(const int16_t *pcm, size_t frames)
{
    unsigned count = 0;
    for(size_t i = 1; i < frames; i++)
        if((pcm[i * 2] >= 0) != (pcm[(i - 1) * 2] >= 0))
            count++;
    return count;
}

static void kct_guition_witch_test_sound(void)
{
    witch_sound_state sound = {0};
    witch_sound_command cmd = {0};
    int16_t pcm[WITCH_AUDIO_BLOCK * WITCH_AUDIO_CHANNELS];
    witch_sound_render(&sound, &cmd, pcm, WITCH_AUDIO_BLOCK);
    kct_unit_test_check(pcm_peak(pcm, WITCH_AUDIO_BLOCK) == 0u, "idle audio silence");
    cmd.rising = true;
    cmd.power = 10u;
    witch_sound_render(&sound, &cmd, pcm, WITCH_AUDIO_BLOCK);
    const unsigned low_cross = zero_crossings(pcm, WITCH_AUDIO_BLOCK);
    cmd.power = 90u;
    witch_sound_render(&sound, &cmd, pcm, WITCH_AUDIO_BLOCK);
    const unsigned charge_peak = pcm_peak(pcm, WITCH_AUDIO_BLOCK);
    kct_unit_test_check(charge_peak > 0u && zero_crossings(pcm, WITCH_AUDIO_BLOCK) > low_cross,
        "charge pitch increases");
    cmd.rising = false;
    cmd.casts++;
    witch_sound_render(&sound, &cmd, pcm, WITCH_AUDIO_BLOCK);
    kct_unit_test_check(pcm_peak(pcm, WITCH_AUDIO_BLOCK) > charge_peak * 2u, "louder lightning burst");
    const unsigned remaining = sound.fire_left;
    witch_sound_render(&sound, &cmd, pcm, WITCH_AUDIO_BLOCK);
    kct_unit_test_check(sound.fire_left < remaining, "same cast does not retrigger");
    for(unsigned i = 0; i < 40; i++)
        witch_sound_render(&sound, &cmd, pcm, WITCH_AUDIO_BLOCK);
    kct_unit_test_check(pcm_peak(pcm, WITCH_AUDIO_BLOCK) == 0u, "burst decays to silence");
    cmd.hits++;
    witch_sound_render(&sound, &cmd, pcm, WITCH_AUDIO_BLOCK);
    kct_unit_test_check(pcm_peak(pcm, WITCH_AUDIO_BLOCK) > 0u, "separate pumpkin impact sound");
    cmd.muted = true;
    cmd.casts++;
    witch_sound_render(&sound, &cmd, pcm, WITCH_AUDIO_BLOCK);
    kct_unit_test_check(pcm_peak(pcm, WITCH_AUDIO_BLOCK) == 0u, "mute suppresses all effects");
    cmd.muted = false;
    witch_sound_render(&sound, &cmd, pcm, WITCH_AUDIO_BLOCK);
    kct_unit_test_check(pcm_peak(pcm, WITCH_AUDIO_BLOCK) == 0u, "muted cast not replayed on unmute");
}

int main(void)
{
    kct_guition_witch_test_touch_power();
    kct_guition_witch_test_outcomes();
    kct_guition_witch_test_round();
    kct_guition_witch_test_perfect_round();
    kct_guition_witch_test_explosion();
    kct_guition_witch_test_sound();
    printf(
        "PASS: witch pumpkin blast aim, moving targets, three-shot, replay, explosion timing, cast events and PCM audio.\n");

    return EXIT_SUCCESS;
}

// End of file.
