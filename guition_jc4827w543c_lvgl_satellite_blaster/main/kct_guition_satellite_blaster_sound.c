///
/// @file kct_guition_satellite_blaster_sound.c
///
/// @brief Procedural thrusters, pulse lasers, impact noise and three-note cues.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include "kct_guition_satellite_blaster_sound.h"

static int kct_satellite_wave(uint32_t *phase, unsigned hz)
{
    *phase += hz * (UINT32_MAX / KCT_SATELLITE_AUDIO_RATE);
    const int ramp = (int)(*phase >> 19);
    return ramp < 4096 ? ramp - 2048 : 6143 - ramp;
}

void kct_satellite_sound_render(kct_satellite_sound_state *s, const kct_satellite_sound_command *c, int16_t *pcm,
    size_t frames)
{
    if(c->shots != s->shots)
        s->shot_left = 3969;
    if(c->bursts != s->bursts)
        s->burst_left = 11025;
    if(c->cues != s->cues)
        s->cue_left = 15876;
    s->shots = c->shots;
    s->bursts = c->bursts;
    s->cues = c->cues;
    if(c->muted)
    {
        s->shot_left = s->burst_left = s->cue_left = s->gain = 0;
    }
    for(size_t i = 0; i < frames; ++i)
    {
        int sample = 0;
        if(c->engine && !c->muted && s->gain < 256)
            ++s->gain;
        if(!c->engine && s->gain > 0)
            --s->gain;
        if(s->gain)
            sample += kct_satellite_wave(&s->engine, 89) * s->gain / 512;
        if(s->shot_left)
        {
            const int left = --s->shot_left;
            sample += kct_satellite_wave(&s->laser, 310 + left / 3) * left / 2400;
        }
        if(s->burst_left)
        {
            s->noise = s->noise * 1664525u + 1013904223u;
            s->filter += ((int)(s->noise >> 17) - 16384 - s->filter) / 5;
            sample += s->filter * --s->burst_left / 12500;
        }
        if(s->cue_left)
        {
            const int left = --s->cue_left;
            const unsigned note = left / 5292;
            const unsigned hz = c->descending ? 196 + 98 * note : 784 - 130 * note;
            sample += kct_satellite_wave(&s->tone, hz) * (left % 5292) / 3600;
        }
        pcm[2 * i] = pcm[2 * i + 1] = (int16_t)sample;
    }
}

// End of file.
