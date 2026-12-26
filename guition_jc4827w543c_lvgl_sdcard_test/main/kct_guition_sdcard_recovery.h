///
/// @file kct_guition_sdcard_recovery.h
///
/// @brief Application-local recovery policy for transient display and input faults.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#pragma once

#include <stdbool.h>
#include <stdint.h>

enum
{
    KCT_SDCARD_TOUCH_RETRY_LIMIT = 8,
    KCT_SDCARD_DRAW_RETRY_LIMIT = 3
};

typedef struct
{
    uint8_t touch_errors;
    uint8_t draw_errors;
    bool pressed;
    bool suppress_contact;
    bool release_seen;
    bool repaint;
} kct_guition_sdcard_recovery;

/// @brief Filter a GT911 report, keeping the last contact on an empty successful poll.
/// @details A failed read releases LVGL's pointer but cannot generate an operation.
/// An interrupted contact is ignored until a fresh release report arrives.
void kct_guition_sdcard_touch_sample(kct_guition_sdcard_recovery *recovery,
    bool valid, bool fresh, bool pressed);

/// @brief Finish input dispatch before rearming an interrupted contact.
/// @details Keep release events blocked until the LVGL handler has returned.
void kct_guition_sdcard_input_cycle_complete(kct_guition_sdcard_recovery *recovery);

/// @brief Record a failed display transfer; discard any interrupted contact.
void kct_guition_sdcard_draw_failed(kct_guition_sdcard_recovery *recovery);

/// @brief Record a successful complete repaint.
void kct_guition_sdcard_draw_recovered(kct_guition_sdcard_recovery *recovery);

/// @brief Only persistent faults require reinitialising the touch/display session.
bool kct_guition_sdcard_restart_required(const kct_guition_sdcard_recovery *recovery);

/// @brief Disallow button events from a released or interrupted contact during a fault.
bool kct_guition_sdcard_input_allowed(const kct_guition_sdcard_recovery *recovery);

// End of file.
