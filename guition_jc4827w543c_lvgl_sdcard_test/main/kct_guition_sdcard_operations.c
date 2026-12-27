///
/// @file kct_guition_sdcard_operations.c
///
/// @brief Execute SD-card lifecycle and verified text-file writes.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <stdlib.h>
#include <string.h>

#include "kct_guition_sdcard_operations.h"

const kct_guition_sdcard_fixture kct_guition_sdcard_fixtures[KCT_SDCARD_TEST_COUNT] =
{
    { "KCTSD01.TXT", "32 B", "01 Quick check. Hello SD card!\n", 32u },
    { "KCTSD02.TXT", "128 B", "02 Small file: sunrise over the hills.\n", 128u },
    { "KCTSD03.TXT", "512 B", "03 Sector: the river follows the valley.\n", 512u },
    { "KCTSD04.TXT", "2 KiB", "04 Multi-sector: stars light the sky.\n", 2048u },
    { "KCTSD05.TXT", "8 KiB", "05 Larger file: waves roll onto shore.\n", 8192u },
    { "KCTSD06.TXT", "64 KiB", "06 Limit test: the forest wakes at dawn.\n", 65536u }
};

bool kct_guition_sdcard_can_execute(kct_guition_sdcard_state state, kct_guition_sdcard_command command)
{
    if(command == KCT_SDCARD_STOP)
    {
        return true;
    }
    if(command == KCT_SDCARD_MOUNT)
    {
        return state == KCT_SDCARD_UNMOUNTED;
    }
    if(command == KCT_SDCARD_UNMOUNT)
    {
        return state == KCT_SDCARD_MOUNTED || state == KCT_SDCARD_CLEANUP_REQUIRED;
    }

    return command >= KCT_SDCARD_WRITE_1 && command < KCT_SDCARD_MOUNT && state == KCT_SDCARD_MOUNTED;
}

bool kct_guition_sdcard_make_text(const kct_guition_sdcard_fixture *fixture, char *text, size_t capacity)
{
    if(fixture == NULL || text == NULL || fixture->text == NULL || fixture->length >= capacity)
    {
        return false;
    }

    const size_t pattern_length = strlen(fixture->text);
    if(pattern_length == 0u)
    {
        return false;
    }

    // Include the fixture's own distinct sentence and repeat it to the exact byte count.
    for(size_t offset = 0u; offset < fixture->length;)
    {
        const size_t remaining = fixture->length - offset;
        const size_t count = remaining < pattern_length ? remaining : pattern_length;
        memcpy(text + offset, fixture->text, count);
        offset += count;
    }
    text[fixture->length] = '\0';

    return true;
}

kct_guition_sdcard_result kct_guition_sdcard_execute(kct_storage_controllers *storage, kct_guition_sdcard_state state,
    kct_guition_sdcard_command command)
{
    kct_guition_sdcard_result result =
    {
        .command = command,
        .state = state,
        .stage = KCT_SDCARD_STAGE_COMMAND,
        .error = ESP_ERR_INVALID_STATE
    };

    if(storage == NULL || !kct_guition_sdcard_can_execute(state, command))
    {
        return result;
    }

    if(command == KCT_SDCARD_MOUNT || command == KCT_SDCARD_UNMOUNT || command == KCT_SDCARD_STOP)
    {
        if(command == KCT_SDCARD_MOUNT)
        {
            result.stage = KCT_SDCARD_STAGE_MOUNT;
            result.error = kct_storage_controllers_initialize_from_build_profile(storage);
        }
        else
        {
            result.stage = KCT_SDCARD_STAGE_UNMOUNT;
            result.error = (storage->sdcard.mounted || storage->sdcard.bus_owned) ?
                kct_storage_controllers_deinitialize(storage) :
                ESP_OK;
        }

        // A failed operation can retain the bus or the filesystem. Never allow another mount or
        // a write until that ownership has been released successfully.
        if(result.error == ESP_OK && command == KCT_SDCARD_MOUNT && storage->sdcard.mounted)
        {
            result.state = KCT_SDCARD_MOUNTED;
        }
        else
        {
            result.state = (storage->sdcard.mounted || storage->sdcard.bus_owned) ? KCT_SDCARD_CLEANUP_REQUIRED :
                                                                                    KCT_SDCARD_UNMOUNTED;
        }
        if(result.error == ESP_OK &&
            result.state != (command == KCT_SDCARD_MOUNT ? KCT_SDCARD_MOUNTED : KCT_SDCARD_UNMOUNTED))
        {
            result.error = ESP_ERR_INVALID_STATE;
        }
        return result;
    }

    const kct_guition_sdcard_fixture *fixture = &kct_guition_sdcard_fixtures[command];
    const size_t capacity = fixture->length + 1u;
    char *expected = malloc(capacity);
    char *actual = calloc(capacity, 1u);
    result.stage = KCT_SDCARD_STAGE_ALLOCATE;
    result.error = ESP_ERR_NO_MEM;

    if(expected != NULL && actual != NULL && kct_guition_sdcard_make_text(fixture, expected, capacity))
    {
        result.stage = KCT_SDCARD_STAGE_WRITE;
        result.error = kct_storage_controllers_write_text(storage, fixture->filename, expected);
        if(result.error == ESP_OK)
        {
            result.stage = KCT_SDCARD_STAGE_READ;
            result.error = kct_storage_controllers_read_text(storage, fixture->filename, actual, capacity);
            if(result.error == ESP_OK)
            {
                result.stage = KCT_SDCARD_STAGE_VERIFY;
                result.error = memcmp(expected, actual, capacity) == 0 ? ESP_OK : ESP_ERR_INVALID_RESPONSE;
            }
        }
    }

    free(actual);
    free(expected);

    // A removed card (or other filesystem error) can leave a registered but unusable volume.
    // Never issue another write against that mount: require an explicit cleanup and fresh mount.
    // An allocation failure or content mismatch alone does not invalidate the filesystem.
    if(result.error != ESP_OK && (result.stage == KCT_SDCARD_STAGE_WRITE || result.stage == KCT_SDCARD_STAGE_READ))
    {
        result.state =
            (storage->sdcard.mounted || storage->sdcard.bus_owned) ? KCT_SDCARD_CLEANUP_REQUIRED : KCT_SDCARD_UNMOUNTED;
    }

    return result;
}

// End of file.
