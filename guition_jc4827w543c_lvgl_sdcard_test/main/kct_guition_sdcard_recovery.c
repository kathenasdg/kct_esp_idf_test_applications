///
/// @file kct_guition_sdcard_recovery.c
///
/// @brief Input filtering and bounded display recovery decisions.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include "kct_guition_sdcard_recovery.h"

static void kct_guition_sdcard_interrupt_contact(kct_guition_sdcard_recovery *recovery)
{
    recovery->suppress_contact |= recovery->pressed;
    recovery->pressed = false;
    recovery->release_seen = false;
}

void kct_guition_sdcard_touch_sample(kct_guition_sdcard_recovery *recovery,
    bool valid, bool fresh, bool pressed)
{
    if(!valid)
    {
        kct_guition_sdcard_interrupt_contact(recovery);
        if(recovery->touch_errors < KCT_SDCARD_TOUCH_RETRY_LIMIT)
        {
            recovery->touch_errors++;
        }
        recovery->repaint = true;
        return;
    }

    recovery->touch_errors = 0u;

    if(fresh)
    {
        recovery->release_seen = !pressed && recovery->suppress_contact;
        recovery->pressed = pressed && !recovery->suppress_contact;
    }
}

void kct_guition_sdcard_input_cycle_complete(kct_guition_sdcard_recovery *recovery)
{
    if(recovery->release_seen)
    {
        recovery->suppress_contact = false;
        recovery->release_seen = false;
    }
}

void kct_guition_sdcard_draw_failed(kct_guition_sdcard_recovery *recovery)
{
    kct_guition_sdcard_interrupt_contact(recovery);
    if(recovery->draw_errors < KCT_SDCARD_DRAW_RETRY_LIMIT)
    {
        recovery->draw_errors++;
    }
    recovery->repaint = true;
}

void kct_guition_sdcard_draw_recovered(kct_guition_sdcard_recovery *recovery)
{
    recovery->draw_errors = 0u;
    recovery->repaint = false;
}

bool kct_guition_sdcard_restart_required(const kct_guition_sdcard_recovery *recovery)
{
    return recovery->touch_errors >= KCT_SDCARD_TOUCH_RETRY_LIMIT ||
        recovery->draw_errors >= KCT_SDCARD_DRAW_RETRY_LIMIT;
}

bool kct_guition_sdcard_input_allowed(const kct_guition_sdcard_recovery *recovery)
{
    return recovery->touch_errors == 0u && recovery->draw_errors == 0u &&
        !recovery->suppress_contact;
}

// End of file.
