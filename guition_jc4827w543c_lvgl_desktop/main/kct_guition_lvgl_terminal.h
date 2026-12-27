///
/// @file kct_guition_lvgl_terminal.h
///
/// @brief Typed local desktop command interpreter.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum
{
    KCT_TERMINAL_OUTPUT,
    KCT_TERMINAL_CLEAR,
    KCT_TERMINAL_HOME
} kct_guition_terminal_action;

kct_guition_terminal_action kct_guition_terminal_execute(const char *command, uint64_t uptime_seconds, uint32_t fps,
    uint32_t touches, char *output, size_t capacity);

// End of file.
