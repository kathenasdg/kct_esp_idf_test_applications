///
/// @file kct_guition_starlink_blaster_audio.h
///
/// @brief Audio worker interface.
///
/// License: GPL-3.0-or-later
///

#pragma once

#include "kct_guition_starlink_blaster_sound.h"

bool kct_star_audio_start(void);
void kct_star_audio_submit(const kct_star_sound_command *command);
bool kct_star_audio_available(void);
void kct_star_audio_stop(void);

// End of file.
