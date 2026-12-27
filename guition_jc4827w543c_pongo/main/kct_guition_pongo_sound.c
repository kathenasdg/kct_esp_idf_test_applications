///
/// @file kct_guition_pongo_sound.c
///
/// @brief Generate arcade sound effects for the Pongo game.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include "kct_guition_pongo_sound.h"

size_t kct_guition_pongo_sound_render(kct_guition_pongo_sound sound, int16_t *pcm, size_t capacity_frames)
{
    unsigned first_hz, second_hz, duration_ms;
    switch(sound)
    {
        case KCT_PONGO_SOUND_WALL:
            first_hz = 350;
            second_hz = 350;
            duration_ms = 25;
            break;
        case KCT_PONGO_SOUND_PADDLE:
            first_hz = 660;
            second_hz = 660;
            duration_ms = 35;
            break;
        case KCT_PONGO_SOUND_SCORE:
            first_hz = 220;
            second_hz = 160;
            duration_ms = 75;
            break;
        case KCT_PONGO_SOUND_WIN:
            first_hz = 660;
            second_hz = 990;
            duration_ms = 100;
            break;
        case KCT_PONGO_SOUND_LOSS:
            first_hz = 330;
            second_hz = 165;
            duration_ms = 100;
            break;
        default:
            return 0;
    }

    const size_t frames = KCT_PONGO_AUDIO_RATE * duration_ms / 1000u;
    if(!pcm || capacity_frames < frames)
    {
        return 0;
    }

    const unsigned ramp = KCT_PONGO_AUDIO_RATE / 250u;
    unsigned phase = 0;

    for(size_t i = 0; i < frames; ++i)
    {
        // A quiet triangle wave and short fade avoid sharp clicks at the ends.
        unsigned distance = phase < KCT_PONGO_AUDIO_RATE / 2u ? phase : KCT_PONGO_AUDIO_RATE - phase;
        int value = (int)(distance * 16000u / KCT_PONGO_AUDIO_RATE) - 4000;
        size_t gain = i < frames - 1u - i ? i : frames - 1u - i;
        if(gain < ramp)
        {
            value = value * (int)gain / (int)ramp;
        }

        pcm[i * 2u] = pcm[i * 2u + 1u] = (int16_t)value;
        phase += i < frames / 2u ? first_hz : second_hz;
        if(phase >= KCT_PONGO_AUDIO_RATE)
        {
            phase -= KCT_PONGO_AUDIO_RATE;
        }
    }

    return frames;
}

// End of file.
