///
/// @file kct_guition_witch_sound.h
///
/// @brief Synthesise spell and impact sounds for Witch Pumpkin Shy.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

enum
{
    WITCH_AUDIO_RATE = 44100,
    WITCH_AUDIO_CHANNELS = 2,
    WITCH_AUDIO_BLOCK = 441
};

typedef struct
{
    uint32_t casts, hits;
    unsigned power;
    bool rising, muted, stop;
} witch_sound_command;

typedef struct
{
    uint32_t casts, hits, noise, charge_phase, rumble_phase;
    unsigned fire_left, hit_left;
    int charge_gain, filtered_noise;
} witch_sound_state;

void witch_sound_render(witch_sound_state *state, const witch_sound_command *command, int16_t *pcm, size_t frames);

// End of file.
