///
/// @file kct_guition_sdcard_operations_test.c
///
/// @brief Host tests using a fake KCT storage facade; no real card is accessed.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "kct_guition_sdcard_operations.h"
#include "kct_guition_sdcard_recovery.h"

static char recorded[65537u];
static char filename[16u];
static esp_err_t mount_error;
static esp_err_t unmount_error;
static esp_err_t write_error;
static esp_err_t read_error;
static bool retain_bus;
static bool corrupt_read;
static bool short_read;
static unsigned int writes;
static unsigned int reads;

esp_err_t kct_storage_controllers_initialize_from_build_profile(kct_storage_controllers *storage)
{
    storage->sdcard.mounted = mount_error == ESP_OK;
    storage->sdcard.bus_owned = storage->sdcard.mounted || retain_bus;

    return mount_error;
}

esp_err_t kct_storage_controllers_deinitialize(kct_storage_controllers *storage)
{
    if(unmount_error == ESP_OK)
    {
        storage->sdcard.mounted = false;
        storage->sdcard.bus_owned = false;
    }

    return unmount_error;
}

esp_err_t kct_storage_controllers_write_text(const kct_storage_controllers *storage, const char *name, const char *text)
{
    assert(storage->sdcard.mounted);
    writes++;
    if(write_error != ESP_OK)
    {
        return write_error;
    }
    assert(strlen(name) < sizeof(filename));
    assert(strlen(text) < sizeof(recorded));
    strcpy(filename, name);
    strcpy(recorded, text);

    return ESP_OK;
}

esp_err_t kct_storage_controllers_read_text(const kct_storage_controllers *storage, const char *name, char *text,
    size_t capacity)
{
    assert(storage->sdcard.mounted);
    assert(strcmp(name, filename) == 0);
    assert(strlen(recorded) + 1u == capacity);
    reads++;
    if(read_error != ESP_OK)
    {
        return read_error;
    }

    memcpy(text, recorded, short_read ? capacity - 2u : capacity);
    if(corrupt_read)
    {
        text[0] ^= 1;
    }

    return ESP_OK;
}

static void kct_guition_sdcard_test_fixtures(void)
{
    static const size_t lengths[] = {32u, 128u, 512u, 2048u, 8192u, 65536u};
    static char text[65537u];
    char first_bytes[KCT_SDCARD_TEST_COUNT][3];

    for(size_t index = 0u; index < KCT_SDCARD_TEST_COUNT; index++)
    {
        const kct_guition_sdcard_fixture *fixture = &kct_guition_sdcard_fixtures[index];
        assert(fixture->length == lengths[index]);
        assert(!kct_guition_sdcard_make_text(fixture, text, fixture->length));
        assert(kct_guition_sdcard_make_text(fixture, text, fixture->length + 1u));
        assert(strlen(text) == lengths[index]);
        assert(strncmp(text, fixture->text,
                   strlen(fixture->text) < lengths[index] ? strlen(fixture->text) : lengths[index]) == 0);
        memcpy(first_bytes[index], text, 2u);
        first_bytes[index][2] = '\0';

        for(size_t offset = 0u; offset < fixture->length; offset++)
        {
            assert((text[offset] >= ' ' && text[offset] <= '~') || text[offset] == '\n');
        }
        for(size_t previous = 0u; previous < index; previous++)
        {
            assert(strcmp(first_bytes[previous], first_bytes[index]) != 0);
            assert(strcmp(kct_guition_sdcard_fixtures[previous].filename, fixture->filename) != 0);
        }
    }
}

/// @brief Model the GUI behaviour around a brief or persistent controller disturbance.
static void kct_guition_sdcard_test_recovery(void)
{
    kct_guition_sdcard_recovery recovery = {0};

    // A no-report poll is not a release.
    kct_guition_sdcard_touch_sample(&recovery, true, true, true);
    kct_guition_sdcard_touch_sample(&recovery, true, false, false);
    assert(recovery.pressed && kct_guition_sdcard_input_allowed(&recovery));

    // A single failed touch read cannot dispatch a synthetic click or stop graphics.
    kct_guition_sdcard_touch_sample(&recovery, false, false, false);
    assert(!recovery.pressed && recovery.repaint);
    assert(!kct_guition_sdcard_input_allowed(&recovery));
    assert(!kct_guition_sdcard_restart_required(&recovery));

    kct_guition_sdcard_touch_sample(&recovery, true, false, false);
    assert(recovery.touch_errors == 0u && recovery.repaint);
    assert(!kct_guition_sdcard_input_allowed(&recovery));
    kct_guition_sdcard_draw_recovered(&recovery);
    assert(!recovery.repaint);
    kct_guition_sdcard_touch_sample(&recovery, true, true, true);
    assert(!recovery.pressed && !kct_guition_sdcard_input_allowed(&recovery));
    kct_guition_sdcard_touch_sample(&recovery, true, true, false);
    assert(!kct_guition_sdcard_input_allowed(&recovery));
    kct_guition_sdcard_input_cycle_complete(&recovery);
    assert(kct_guition_sdcard_input_allowed(&recovery));
    kct_guition_sdcard_touch_sample(&recovery, true, true, true);
    assert(recovery.pressed);

    // Even when input was pressed before a display fault, its release cannot issue a command.
    kct_guition_sdcard_draw_failed(&recovery);
    assert(!kct_guition_sdcard_input_allowed(&recovery));
    assert(!kct_guition_sdcard_restart_required(&recovery));
    kct_guition_sdcard_draw_recovered(&recovery);
    kct_guition_sdcard_touch_sample(&recovery, true, true, false);
    assert(!kct_guition_sdcard_input_allowed(&recovery));
    kct_guition_sdcard_input_cycle_complete(&recovery);
    assert(kct_guition_sdcard_input_allowed(&recovery));

    for(unsigned int index = 1u; index <= KCT_SDCARD_TOUCH_RETRY_LIMIT; index++)
    {
        kct_guition_sdcard_touch_sample(&recovery, false, false, false);
        assert(kct_guition_sdcard_restart_required(&recovery) == (index == KCT_SDCARD_TOUCH_RETRY_LIMIT));
    }
    // A successful input poll must not leave the touch-fault latch set.
    kct_guition_sdcard_touch_sample(&recovery, true, false, false);
    assert(!kct_guition_sdcard_restart_required(&recovery));

    for(unsigned int index = 1u; index <= KCT_SDCARD_DRAW_RETRY_LIMIT; index++)
    {
        kct_guition_sdcard_draw_failed(&recovery);
        assert(kct_guition_sdcard_restart_required(&recovery) == (index == KCT_SDCARD_DRAW_RETRY_LIMIT));
    }
    kct_guition_sdcard_draw_recovered(&recovery);
    assert(kct_guition_sdcard_input_allowed(&recovery));
    assert(!kct_guition_sdcard_restart_required(&recovery));

    // Repeat separate, transient disturbances; successful recovery resets their counters.
    for(unsigned int cycle = 0u; cycle < 50u; cycle++)
    {
        kct_guition_sdcard_touch_sample(&recovery, false, false, false);
        kct_guition_sdcard_touch_sample(&recovery, true, false, false);
        kct_guition_sdcard_draw_failed(&recovery);
        kct_guition_sdcard_draw_recovered(&recovery);
        assert(kct_guition_sdcard_input_allowed(&recovery));
        assert(!kct_guition_sdcard_restart_required(&recovery));
    }
}

int main(void)
{
    kct_guition_sdcard_test_fixtures();
    kct_guition_sdcard_test_recovery();
    kct_storage_controllers storage = {0};
    assert(!kct_guition_sdcard_can_execute(KCT_SDCARD_UNMOUNTED, KCT_SDCARD_WRITE_1));
    assert(!kct_guition_sdcard_can_execute(KCT_SDCARD_UNMOUNTED, KCT_SDCARD_UNMOUNT));
    assert(!kct_guition_sdcard_can_execute(KCT_SDCARD_MOUNTED, KCT_SDCARD_MOUNT));
    assert(!kct_guition_sdcard_can_execute(KCT_SDCARD_MOUNTED, (kct_guition_sdcard_command)99));
    kct_guition_sdcard_result result = kct_guition_sdcard_execute(&storage, KCT_SDCARD_UNMOUNTED, KCT_SDCARD_WRITE_1);
    assert(result.error == ESP_ERR_INVALID_STATE && writes == 0u);

    mount_error = ESP_FAIL;
    result = kct_guition_sdcard_execute(&storage, KCT_SDCARD_UNMOUNTED, KCT_SDCARD_MOUNT);
    assert(result.error == ESP_FAIL && result.state == KCT_SDCARD_UNMOUNTED);
    retain_bus = true;
    result = kct_guition_sdcard_execute(&storage, KCT_SDCARD_UNMOUNTED, KCT_SDCARD_MOUNT);
    assert(result.error == ESP_FAIL && result.state == KCT_SDCARD_CLEANUP_REQUIRED);
    assert(!kct_guition_sdcard_can_execute(result.state, KCT_SDCARD_MOUNT));
    assert(!kct_guition_sdcard_can_execute(result.state, KCT_SDCARD_WRITE_1));

    result = kct_guition_sdcard_execute(&storage, result.state, KCT_SDCARD_UNMOUNT);
    assert(result.error == ESP_OK && result.state == KCT_SDCARD_UNMOUNTED);

    mount_error = ESP_OK;
    retain_bus = false;
    result = kct_guition_sdcard_execute(&storage, result.state, KCT_SDCARD_MOUNT);
    assert(result.error == ESP_OK && result.state == KCT_SDCARD_MOUNTED);

    for(unsigned int index = 0u; index < KCT_SDCARD_TEST_COUNT; index++)
    {
        result = kct_guition_sdcard_execute(&storage, result.state, (kct_guition_sdcard_command)index);
        assert(result.error == ESP_OK && result.stage == KCT_SDCARD_STAGE_VERIFY);
        assert(result.state == KCT_SDCARD_MOUNTED);
        assert(strlen(recorded) == kct_guition_sdcard_fixtures[index].length);
        assert(strcmp(filename, kct_guition_sdcard_fixtures[index].filename) == 0);
    }
    assert(writes == KCT_SDCARD_TEST_COUNT && reads == KCT_SDCARD_TEST_COUNT);

    write_error = ESP_FAIL;
    result = kct_guition_sdcard_execute(&storage, result.state, KCT_SDCARD_WRITE_1);
    assert(result.error == ESP_FAIL && result.stage == KCT_SDCARD_STAGE_WRITE);
    assert(reads == KCT_SDCARD_TEST_COUNT);
    assert(result.state == KCT_SDCARD_CLEANUP_REQUIRED);
    assert(!kct_guition_sdcard_can_execute(result.state, KCT_SDCARD_WRITE_1));
    assert(!kct_guition_sdcard_can_execute(result.state, KCT_SDCARD_MOUNT));
    write_error = ESP_OK;
    result = kct_guition_sdcard_execute(&storage, result.state, KCT_SDCARD_UNMOUNT);
    assert(result.error == ESP_OK && result.state == KCT_SDCARD_UNMOUNTED);
    result = kct_guition_sdcard_execute(&storage, result.state, KCT_SDCARD_MOUNT);
    assert(result.error == ESP_OK && result.state == KCT_SDCARD_MOUNTED);

    read_error = ESP_ERR_NOT_FOUND;
    result = kct_guition_sdcard_execute(&storage, result.state, KCT_SDCARD_WRITE_1);
    assert(result.error == ESP_ERR_NOT_FOUND && result.stage == KCT_SDCARD_STAGE_READ);
    assert(result.state == KCT_SDCARD_CLEANUP_REQUIRED);
    read_error = ESP_OK;
    result = kct_guition_sdcard_execute(&storage, result.state, KCT_SDCARD_UNMOUNT);
    assert(result.error == ESP_OK && result.state == KCT_SDCARD_UNMOUNTED);
    result = kct_guition_sdcard_execute(&storage, result.state, KCT_SDCARD_MOUNT);
    assert(result.error == ESP_OK && result.state == KCT_SDCARD_MOUNTED);
    corrupt_read = true;
    result = kct_guition_sdcard_execute(&storage, result.state, KCT_SDCARD_WRITE_2);
    assert(result.error == ESP_ERR_INVALID_RESPONSE && result.stage == KCT_SDCARD_STAGE_VERIFY);
    corrupt_read = false;
    short_read = true;
    result = kct_guition_sdcard_execute(&storage, result.state, KCT_SDCARD_WRITE_2);
    assert(result.error == ESP_ERR_INVALID_RESPONSE && result.stage == KCT_SDCARD_STAGE_VERIFY);

    unmount_error = ESP_FAIL;
    result = kct_guition_sdcard_execute(&storage, result.state, KCT_SDCARD_UNMOUNT);
    assert(result.error == ESP_FAIL && result.state == KCT_SDCARD_CLEANUP_REQUIRED);
    assert(storage.sdcard.mounted && storage.sdcard.bus_owned);
    unmount_error = ESP_OK;
    result = kct_guition_sdcard_execute(&storage, result.state, KCT_SDCARD_UNMOUNT);
    assert(result.error == ESP_OK && result.state == KCT_SDCARD_UNMOUNTED);
    assert(!storage.sdcard.mounted && !storage.sdcard.bus_owned);
    result = kct_guition_sdcard_execute(&storage, result.state, KCT_SDCARD_MOUNT);
    assert(result.error == ESP_OK && result.state == KCT_SDCARD_MOUNTED);
    result = kct_guition_sdcard_execute(&storage, result.state, KCT_SDCARD_STOP);
    assert(result.error == ESP_OK && result.state == KCT_SDCARD_UNMOUNTED);
    result = kct_guition_sdcard_execute(&storage, result.state, KCT_SDCARD_STOP);
    assert(result.error == ESP_OK && result.state == KCT_SDCARD_UNMOUNTED);

    // Exercise repeated removals and insertions, including attempts to mount an absent card.
    short_read = false;
    for(unsigned int cycle = 0u; cycle < 50u; cycle++)
    {
        mount_error = ESP_ERR_TIMEOUT;
        result = kct_guition_sdcard_execute(&storage, result.state, KCT_SDCARD_MOUNT);
        assert(result.error == ESP_ERR_TIMEOUT && result.state == KCT_SDCARD_UNMOUNTED);
        mount_error = ESP_OK;
        result = kct_guition_sdcard_execute(&storage, result.state, KCT_SDCARD_MOUNT);
        assert(result.error == ESP_OK && result.state == KCT_SDCARD_MOUNTED);
        result = kct_guition_sdcard_execute(&storage, result.state, KCT_SDCARD_WRITE_1);
        assert(result.error == ESP_OK && result.state == KCT_SDCARD_MOUNTED);
        result = kct_guition_sdcard_execute(&storage, result.state, KCT_SDCARD_UNMOUNT);
        assert(result.error == ESP_OK && result.state == KCT_SDCARD_UNMOUNTED);
        assert(!storage.sdcard.mounted && !storage.sdcard.bus_owned);
    }

    puts("SD fixtures, six verified writes, 50 simulated card cycles and GUI recovery policy: PASS.");
    return 0;
}

// End of file.
