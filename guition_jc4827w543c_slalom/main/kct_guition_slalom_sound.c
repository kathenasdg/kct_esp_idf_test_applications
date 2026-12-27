///
/// @file kct_guition_slalom_sound.c
///
/// @brief Generate ski turns, falls and crowd-like cheering without audio files.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include "kct_guition_slalom_sound.h"

static int triangle(unsigned phase)
{
    return (int)(phase < 128u ? phase : 255u - phase) - 64;
}

size_t kct_guition_slalom_sound_render(kct_guition_slalom_sound sound, int16_t *pcm, size_t capacity_frames)
{
    unsigned ms;
    switch(sound)
    {
        case KCT_SLALOM_SOUND_TURN:
            ms = 140;
            break;
        case KCT_SLALOM_SOUND_CHEER:
            ms = 700;
            break;
        case KCT_SLALOM_SOUND_FALL:
            ms = 260;
            break;
        case KCT_SLALOM_SOUND_FINISH:
            ms = 700;
            break;
        default:
            return 0;
    }
    const size_t frames = KCT_SLALOM_AUDIO_RATE * ms / 1000u;
    if(!pcm || capacity_frames < frames)
    {
        return 0;
    }
    uint32_t random = 0x1256abcd;
    int low = 0;
    int slow = 0;
    for(size_t i = 0; i < frames; ++i)
    {
        random ^= random << 13;
        random ^= random >> 17;
        random ^= random << 5;
        const int noise = (int)(random & 2047u) - 1024;
        low += (noise - low) / 4;
        slow += (low - slow) / 16;
        int sample;
        if(sound == KCT_SLALOM_SOUND_TURN)
        {
            // Filtered noise imitates the scrape of skis turning on snow.
            sample = (low - slow) * 2;
        }
        else if(sound == KCT_SLALOM_SOUND_FALL)
        {
            sample = slow * 15 + low * 2;
            sample = sample * (int)(frames - i) / (int)frames;
        }
        else
        {
            // A group of slightly different pitches, noise and claps suggests a crowd.
            unsigned p1 = (unsigned)(i * 297u / 256u) & 255u;
            unsigned p2 = (unsigned)(i * 422u / 256u) & 255u;
            unsigned p3 = (unsigned)(i * 553u / 256u) & 255u;
            int voices = triangle(p1) * 11 + triangle(p2) * 9 + triangle(p3) * 7;
            unsigned clap = (unsigned)(i % 5200u);
            sample = voices + low * 3 + (clap < 300u ? noise * 2 : 0);
            if(sound == KCT_SLALOM_SOUND_FINISH)
            {
                sample += triangle((unsigned)(i * (i < frames / 2 ? 655u : 875u) / 256u) & 255u) * 12;
            }
        }
        const size_t ramp = sound == KCT_SLALOM_SOUND_TURN ? 600u : 2500u;
        const size_t edge = i < frames - 1u - i ? i : frames - 1u - i;
        if(edge < ramp)
        {
            sample = sample * (int)edge / (int)ramp;
        }
        pcm[i * 2u] = pcm[i * 2u + 1u] = (int16_t)sample;
    }
    return frames;
}

// End of file.
