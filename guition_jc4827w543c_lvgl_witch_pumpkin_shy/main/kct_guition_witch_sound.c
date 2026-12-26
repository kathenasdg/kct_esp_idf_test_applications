///
/// @file kct_guition_witch_sound.c
///
/// @brief Integer PCM synthesis for charging, lightning and pumpkin impacts.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include "kct_guition_witch_sound.h"

static int triangle(uint32_t phase)
{
    unsigned p = phase >> 16;
    return (p < 32768u ? (int)p : (int)(65535u - p)) * 2 - 32767;
}

static uint32_t step(unsigned hz)
{
    return (uint32_t)(((uint64_t)hz << 32) / WITCH_AUDIO_RATE);
}

void witch_sound_render(witch_sound_state *s, const witch_sound_command *c, int16_t *pcm, size_t n)
{
    enum
    {
        FIRE_FRAMES = WITCH_AUDIO_RATE * 36 / 100,
        HIT_FRAMES = WITCH_AUDIO_RATE * 24 / 100
    };
    if(s->noise == 0u)
    {
        s->noise = 0x6d2b79f5u;
    }
    if(s->casts != c->casts)
    {
        s->casts = c->casts;
        s->fire_left = FIRE_FRAMES;
    }
    if(s->hits != c->hits)
    {
        s->hits = c->hits;
        s->hit_left = HIT_FRAMES;
    }
    if(c->muted || c->stop)
    {
        s->fire_left = 0;
        s->hit_left = 0;
        s->charge_gain = 0;
    }
    unsigned power = c->power > 100u ? 100u : c->power;
    const uint32_t pitch = step(240u + power * 12u);
    for(size_t i = 0; i < n; i++)
    {
        const int desired = c->rising && !c->muted && !c->stop ? 1800 + (int)power * 22 : 0;
        if(s->charge_gain < desired)
        {
            s->charge_gain += (desired - s->charge_gain > 24 ? 24 : desired - s->charge_gain);
        }
        if(s->charge_gain > desired)
        {
            s->charge_gain -= (s->charge_gain - desired > 24 ? 24 : s->charge_gain - desired);
        }
        s->charge_phase += pitch;
        int sample = triangle(s->charge_phase) * s->charge_gain / 32768;
        sample += triangle(s->charge_phase * 2u) * s->charge_gain / 131072;
        if(s->fire_left || s->hit_left)
        {
            s->noise ^= s->noise << 13;
            s->noise ^= s->noise >> 17;
            s->noise ^= s->noise << 5;
            const int noise = (int)(s->noise >> 16) - 32768;
            s->filtered_noise += (noise - s->filtered_noise) / 10;
            s->rumble_phase += step(76u);
            if(s->fire_left)
            {
                const unsigned age = FIRE_FRAMES - s->fire_left;
                const int envelope = (int)((uint64_t)s->fire_left * s->fire_left *
                    19000u / FIRE_FRAMES / FIRE_FRAMES);
                const int crack = age < WITCH_AUDIO_RATE / 35 ? noise :
                    (noise / 3 + s->filtered_noise * 2 / 3);
                sample += crack * envelope / 32768 + triangle(s->rumble_phase) * envelope / 65536;
                s->fire_left--;
            }
            if(s->hit_left)
            {
                const int env = (int)((uint64_t)s->hit_left * s->hit_left *
                    12000u / HIT_FRAMES / HIT_FRAMES);
                sample += (noise / 2 + s->filtered_noise / 2) * env / 32768;
                s->hit_left--;
            }
        }
        if(c->muted || c->stop)
        {
            sample = 0;
        }
        if(sample > 28000)
        {
            sample = 28000;
        }
        if(sample < -28000)
        {
            sample = -28000;
        }
        pcm[2 * i] = pcm[2 * i + 1] = (int16_t)sample;
    }
}

// End of file.
