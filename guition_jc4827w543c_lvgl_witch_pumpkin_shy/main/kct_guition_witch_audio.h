///
/// @file kct_guition_witch_audio.h
///
/// @brief Start and stop the Witch Pumpkin Shy audio worker and submit sound commands.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#pragma once

#include "kct_guition_witch_sound.h"

bool witch_audio_start(void);

void witch_audio_submit(const witch_sound_command *command);

bool witch_audio_available(void);

void witch_audio_stop(void);

// End of file.
