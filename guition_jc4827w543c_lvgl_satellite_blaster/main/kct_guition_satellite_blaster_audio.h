///
/// @file kct_guition_satellite_blaster_audio.h
///
/// @brief Start and stop the Satellite Blaster audio worker and submit sound commands.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#pragma once

#include "kct_guition_satellite_blaster_sound.h"

bool kct_satellite_audio_start(void);

void kct_satellite_audio_submit(const kct_satellite_sound_command *command);

bool kct_satellite_audio_available(void);

void kct_satellite_audio_stop(void);

// End of file.
