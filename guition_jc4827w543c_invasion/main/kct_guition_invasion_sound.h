///
/// @file kct_guition_invasion_sound.h
///
/// @brief Define audio settings and sound generation functions for Invasion.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#pragma once

#include "kct_guition_invasion_scene.h"

enum {
    KCT_INVASION_AUDIO_RATE = 44100,
    KCT_INVASION_AUDIO_CHANNELS = 2,
    KCT_INVASION_AUDIO_MAX_FRAMES = KCT_INVASION_AUDIO_RATE / 10
};

// Generate signed stereo PCM into a caller-owned buffer. Capacity is in frames.
size_t kct_guition_invasion_sound_render(kct_guition_invasion_sound sound,
    int16_t *pcm, size_t capacity_frames);

// End of file.
