///
/// @file kct_guition_invasion_sound.c
///
/// @brief Generate arcade sound effects for the Invasion game.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include "kct_guition_invasion_sound.h"

size_t kct_guition_invasion_sound_render(kct_guition_invasion_sound sound, int16_t *pcm, size_t capacity_frames)
{
    unsigned first_hz, second_hz, duration_ms;
    switch(sound)
    {
        case KCT_INVASION_SOUND_MARCH:
            first_hz = 110;
            second_hz = 95;
            duration_ms = 35;
            break;
        case KCT_INVASION_SOUND_FIRE:
            first_hz = 1350;
            second_hz = 700;
            duration_ms = 45;
            break;
        case KCT_INVASION_SOUND_HIT:
            first_hz = 240;
            second_hz = 120;
            duration_ms = 70;
            break;
        case KCT_INVASION_SOUND_BONUS:
            first_hz = 770;
            second_hz = 1200;
            duration_ms = 95;
            break;
        case KCT_INVASION_SOUND_DAMAGE:
            first_hz = 180;
            second_hz = 65;
            duration_ms = 95;
            break;
        case KCT_INVASION_SOUND_WAVE:
            first_hz = 440;
            second_hz = 880;
            duration_ms = 100;
            break;
        case KCT_INVASION_SOUND_LOSS:
            first_hz = 220;
            second_hz = 75;
            duration_ms = 100;
            break;
        default:
            return 0;
    }
    const size_t frames = KCT_INVASION_AUDIO_RATE * duration_ms / 1000u;
    if(!pcm || capacity_frames < frames)
        return 0;
    const unsigned ramp = KCT_INVASION_AUDIO_RATE / 250u;
    unsigned phase = 0;
    for(size_t i = 0; i < frames; ++i)
    {
        // A quiet triangle wave and short fade avoid sharp clicks at the ends.
        unsigned distance = phase < KCT_INVASION_AUDIO_RATE / 2u ? phase : KCT_INVASION_AUDIO_RATE - phase;
        int value = (int)(distance * 16000u / KCT_INVASION_AUDIO_RATE) - 4000;
        size_t gain = i < frames - 1u - i ? i : frames - 1u - i;
        if(gain < ramp)
            value = value * (int)gain / (int)ramp;
        pcm[i * 2u] = pcm[i * 2u + 1u] = (int16_t)value;
        phase += i < frames / 2u ? first_hz : second_hz;
        if(phase >= KCT_INVASION_AUDIO_RATE)
            phase -= KCT_INVASION_AUDIO_RATE;
    }
    return frames;
}

// End of file.
