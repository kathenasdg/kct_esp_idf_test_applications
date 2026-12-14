///
/// @file kct_guition_slalom_sound.h
///
/// @brief Define the stereo PCM sound generator and its buffer requirements.
///
/// License: GPL-3.0-or-later
///

#pragma once

#include "kct_guition_slalom_scene.h"

enum
{
    KCT_SLALOM_AUDIO_RATE = 44100,
    KCT_SLALOM_AUDIO_CHANNELS = 2,
    KCT_SLALOM_AUDIO_MAX_FRAMES = KCT_SLALOM_AUDIO_RATE * 7 / 10
};

size_t kct_guition_slalom_sound_render(kct_guition_slalom_sound sound,
    int16_t *pcm, size_t capacity_frames);
