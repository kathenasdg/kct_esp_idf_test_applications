///
/// @file kct_guition_pongo_sound.h
///
/// @brief Define audio settings and sound generation functions for Pongo.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#pragma once

#include "kct_guition_pongo_scene.h"

enum
{
    KCT_PONGO_AUDIO_RATE = 44100,
    KCT_PONGO_AUDIO_CHANNELS = 2,
    KCT_PONGO_AUDIO_MAX_FRAMES = KCT_PONGO_AUDIO_RATE / 10
};

// Generate signed stereo PCM into a caller-owned buffer. Capacity is in frames.
size_t kct_guition_pongo_sound_render(kct_guition_pongo_sound sound, int16_t *pcm,
    size_t capacity_frames);

// End of file.
