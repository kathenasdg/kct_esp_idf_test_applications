///
/// @file kct_guition_satellite_blaster_game_test.c
///
/// @brief Exercise all sectors with simulated touch input and render into guarded buffers.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <assert.h>
#include <math.h>

#include "kct_guition_satellite_blaster_sound.h"
#include <stdio.h>
#include <string.h>

#include "kct_guition_satellite_blaster_art.h"

static uint16_t sky[KCT_SATELLITE_PIXELS + 2];
static uint16_t frame[KCT_SATELLITE_PIXELS + 2];

static void kct_satellite_check_frame(const kct_guition_satellite_blaster_game *game)
{
    sky[0] = frame[0] = 123;
    sky[KCT_SATELLITE_PIXELS + 1] = frame[KCT_SATELLITE_PIXELS + 1] = 456;
    kct_satellite_sky(sky + 1, game->level);
    kct_satellite_render(frame + 1, sky + 1, game);
    assert(sky[0] == 123 && frame[0] == 123);
    assert(sky[KCT_SATELLITE_PIXELS + 1] == 456 && frame[KCT_SATELLITE_PIXELS + 1] == 456);
    assert(memcmp(sky + 1, frame + 1, KCT_SATELLITE_PIXELS * sizeof(*sky)) != 0);
}

static void check_controls_and_sound(void)
{
    assert(kct_satellite_contact(32, 240) == KCT_SATELLITE_LEFT);
    assert(kct_satellite_contact(448, 240) == KCT_SATELLITE_RIGHT);
    assert(kct_satellite_contact(32, 180) == KCT_SATELLITE_FORWARD);
    assert(kct_satellite_contact(448, 180) == KCT_SATELLITE_REVERSE);
    assert(kct_satellite_contact(240, 243) == KCT_SATELLITE_FIRE);
    assert(!kct_satellite_contact(160, 220) && !kct_satellite_contact(240, 125));
    kct_guition_satellite_blaster_game g = {0};
    kct_satellite_action(&g);
    kct_satellite_step(&g, KCT_SATELLITE_FORWARD | KCT_SATELLITE_LEFT | KCT_SATELLITE_FIRE);
    assert(g.shots == 1 && g.ship.vx > 0 && g.dy < 0);
    kct_satellite_step(&g, KCT_SATELLITE_REVERSE | KCT_SATELLITE_RIGHT);
    assert(g.ship.vx < 0 && fabsf(g.dy) < 0.001f);

    kct_satellite_sound_state synth = {0};
    kct_satellite_sound_command cmd = {.engine = true, .shots = 1, .bursts = 1, .cues = 1};
    int16_t pcm[2 * KCT_SATELLITE_AUDIO_BLOCK];
    kct_satellite_sound_render(&synth, &cmd, pcm, KCT_SATELLITE_AUDIO_BLOCK);
    int audible = 0;
    for(int i = 0; i < KCT_SATELLITE_AUDIO_BLOCK; ++i)
    {
        assert(pcm[2 * i] == pcm[2 * i + 1]);
        audible += pcm[2 * i] != 0;
    }
    assert(audible > 0);
    cmd.muted = true;
    kct_satellite_sound_render(&synth, &cmd, pcm, KCT_SATELLITE_AUDIO_BLOCK);
    for(int i = 0; i < 2 * KCT_SATELLITE_AUDIO_BLOCK; ++i)
        assert(!pcm[i]);
}

int main(void)
{
    check_controls_and_sound();
    kct_guition_satellite_blaster_game game = {0};
    kct_satellite_check_frame(&game);
    kct_satellite_action(&game);
    kct_satellite_action(&game);
    assert(game.phase == KCT_SATELLITE_PAUSE);
    kct_satellite_step(&game, KCT_SATELLITE_FIRE);
    assert(game.tick == 0);
    kct_satellite_action(&game);
    for(int i = 0; i < 3000 && game.phase == KCT_SATELLITE_PLAY; ++i)
        kct_satellite_step(&game, 0);
    assert(game.phase == KCT_SATELLITE_LOST && game.shields == 0 && game.cleared == 0);
    int expected = 0;
    for(int level = 0; level < KCT_SATELLITE_LEVELS; ++level)
    {
        kct_satellite_action(&game);
        assert(game.level == level && game.shields == 3 && game.score == expected);
        const kct_satellite_sector sector = kct_satellite_sectors[level];
        assert(sector.capacity <= KCT_SATELLITE_TARGETS);
        if(level)
        {
            assert(sector.quota > kct_satellite_sectors[level - 1].quota);
            assert(sector.speed > kct_satellite_sectors[level - 1].speed);
        }
        for(int i = 0; i < 9000 && game.phase == KCT_SATELLITE_PLAY; ++i)
        {
            float best = 1e9f;
            int x = 0, y = 0;
            for(int j = 0; j < KCT_SATELLITE_TARGETS; ++j)
            {
                const kct_satellite_body s = game.satellites[j];
                if(!s.life)
                    continue;
                const float dx = s.x - game.ship.x;
                const float dy = s.y - game.ship.y;
                if(dx * dx + dy * dy < best)
                {
                    best = dx * dx + dy * dy;
                    x = (int)s.x;
                    y = (int)s.y;
                }
            }
            unsigned controls = 0;
            if(best < 1e9f)
            {
                const float dx = x - game.ship.x, dy = y - game.ship.y;
                const float delta = atan2f(game.dx * dy - game.dy * dx, game.dx * dx + game.dy * dy);
                controls = KCT_SATELLITE_FIRE;
                if(fabsf(delta) > 0.022f)
                    controls |= delta > 0 ? KCT_SATELLITE_RIGHT : KCT_SATELLITE_LEFT;
            }
            kct_satellite_step(&game, controls);
            if(i == 20)
                kct_satellite_check_frame(&game);
        }
        expected += sector.quota * 100 * (level + 1);
        assert(game.cleared == sector.quota && game.score == expected);
        assert(game.phase == (level == 4 ? KCT_SATELLITE_WON : KCT_SATELLITE_CLEAR));
        printf("Level %d: %d satellites cleared, %d points total.\n", level + 1, game.cleared, game.score);
    }
    kct_satellite_action(&game);
    assert(game.score == 0 && game.level == 0 && game.phase == KCT_SATELLITE_PLAY);
    game.ship.x = 415.9f;
    game.ship.vx = 80;
    kct_satellite_step(&game, 0);
    assert(game.ship.x >= 64 && game.ship.x < 65);
    kct_satellite_check_frame(&game);
    puts("PASS: controls, audio, mute, title, pause, loss, five sectors, victory, replay, wrapping and RGB565 bounds.");
    return 0;
}

// End of file.
