/// @file kct_guition_starlink_blaster_sound.h
/// @brief Stereo synthesizer for the Guition board.
/// License: GPL-3.0-or-later

#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

enum { KCT_STAR_AUDIO_RATE = 44100, KCT_STAR_AUDIO_CHANNELS = 2, KCT_STAR_AUDIO_BLOCK = 441 };

typedef struct
{
    uint32_t shots, bursts, cues;
    bool engine, descending, muted, stop;
} kct_star_sound_command;

typedef struct
{
    uint32_t shots, bursts, cues, noise, laser, engine, tone;
    int shot_left, burst_left, cue_left, filter, gain;
} kct_star_sound_state;

void kct_star_sound_render(kct_star_sound_state *state, const kct_star_sound_command *command,
    int16_t *pcm, size_t frames);

// End of file.
