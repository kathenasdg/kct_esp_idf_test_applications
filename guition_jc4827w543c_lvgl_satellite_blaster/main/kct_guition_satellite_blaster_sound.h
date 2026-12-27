///
/// @file kct_guition_satellite_blaster_sound.h
///
/// @brief Stereo synthesizer for the Guition board.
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
    KCT_SATELLITE_AUDIO_RATE = 44100,
    KCT_SATELLITE_AUDIO_CHANNELS = 2,
    KCT_SATELLITE_AUDIO_BLOCK = 441
};

typedef struct
{
    uint32_t shots, bursts, cues;
    bool engine, descending, muted, stop;
} kct_satellite_sound_command;

typedef struct
{
    uint32_t shots, bursts, cues, noise, laser, engine, tone;
    int shot_left, burst_left, cue_left, filter, gain;
} kct_satellite_sound_state;

void kct_satellite_sound_render(kct_satellite_sound_state *state, const kct_satellite_sound_command *command,
    int16_t *pcm, size_t frames);

// End of file.
