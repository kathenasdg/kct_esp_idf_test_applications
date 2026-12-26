///
/// @file kct_guition_sdcard_operations.h
///
/// @brief SD-card tester commands, results and deterministic text fixtures.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#pragma once

#include "kct_storage_controllers.h"

typedef enum
{
    KCT_SDCARD_WRITE_1 = 0,
    KCT_SDCARD_WRITE_2,
    KCT_SDCARD_WRITE_3,
    KCT_SDCARD_WRITE_4,
    KCT_SDCARD_WRITE_5,
    KCT_SDCARD_WRITE_6,
    KCT_SDCARD_MOUNT,
    KCT_SDCARD_UNMOUNT,
    KCT_SDCARD_STOP
} kct_guition_sdcard_command;

enum { KCT_SDCARD_TEST_COUNT = KCT_SDCARD_MOUNT };

typedef enum
{
    KCT_SDCARD_UNMOUNTED = 0,
    KCT_SDCARD_MOUNTED,
    KCT_SDCARD_CLEANUP_REQUIRED
} kct_guition_sdcard_state;

typedef enum
{
    KCT_SDCARD_STAGE_MOUNT = 0,
    KCT_SDCARD_STAGE_UNMOUNT,
    KCT_SDCARD_STAGE_ALLOCATE,
    KCT_SDCARD_STAGE_WRITE,
    KCT_SDCARD_STAGE_READ,
    KCT_SDCARD_STAGE_VERIFY,
    KCT_SDCARD_STAGE_COMMAND
} kct_guition_sdcard_stage;

typedef struct
{
    const char *filename;
    const char *size_label;
    const char *text;
    size_t length;
} kct_guition_sdcard_fixture;

extern const kct_guition_sdcard_fixture kct_guition_sdcard_fixtures[KCT_SDCARD_TEST_COUNT];

typedef struct
{
    kct_guition_sdcard_command command;
    kct_guition_sdcard_state state;
    kct_guition_sdcard_stage stage;
    esp_err_t error;
    uint32_t elapsed_ms;
} kct_guition_sdcard_result;

/// @brief Check the command against the last confirmed resource state.
bool kct_guition_sdcard_can_execute(kct_guition_sdcard_state state,
    kct_guition_sdcard_command command);

/// @brief Produce exactly fixture->length ASCII bytes and one terminating NUL.
bool kct_guition_sdcard_make_text(const kct_guition_sdcard_fixture *fixture, char *text,
    size_t capacity);

/// @brief Run one operation. Call only from the storage owner task; do not call LVGL here.
kct_guition_sdcard_result kct_guition_sdcard_execute(kct_storage_controllers *storage,
    kct_guition_sdcard_state state, kct_guition_sdcard_command command);

// End of file.
