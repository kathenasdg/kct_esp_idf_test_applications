///
/// @file kct_guition_sdcard_test.c
///
/// @brief LVGL SD-card test dashboard for the Guition JC4827W543C.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <stdio.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#include "esp_log.h"
#include "esp_timer.h"

#include "kct_device_configuration.h"
#include "kct_device_session.h"
#include "kct_lvgl_system.h"
#include "kct_guition_sdcard_operations.h"
#include "kct_guition_sdcard_recovery.h"

#define KCT_SDCARD_BACKGROUND 0x101923u
#define KCT_SDCARD_PANEL 0x202e3du
#define KCT_SDCARD_TEXT 0xf3f7f9u
#define KCT_SDCARD_MUTED 0xa8b9c8u
#define KCT_SDCARD_TEAL 0x8ce6d9u
#define KCT_SDCARD_GREEN 0x7ee5a5u
#define KCT_SDCARD_RED 0xff9b98u
#define KCT_SDCARD_AMBER 0xffcc80u

static const char *const tag = "kct_sdcard_test";
static kct_device_session session = {0};
static kct_lvgl_system graphics = {0};
static kct_storage_controllers storage = {0};
static QueueHandle_t commands;
static QueueHandle_t results;
static lv_point_t touch_point = {0};
static kct_guition_sdcard_recovery recovery;
static char saved_result[80] = "Ready to mount";
static char saved_detail[160] = "Writes replace KCTSD01.TXT through KCTSD06.TXT.";
static uint32_t result_colour = KCT_SDCARD_TEAL;

// Only the GUI task accesses LVGL, the controls and the following presentation state.
typedef enum
{
    KCT_SDCARD_READY = 0,
    KCT_SDCARD_RUNNING,
    KCT_SDCARD_PASS,
    KCT_SDCARD_FAIL
} kct_guition_sdcard_test_status;

static kct_guition_sdcard_state card_state = KCT_SDCARD_UNMOUNTED;
static kct_guition_sdcard_test_status test_status[KCT_SDCARD_TEST_COUNT];
static bool busy;
static kct_guition_sdcard_command active_command;
static lv_obj_t *buttons[KCT_SDCARD_UNMOUNT + 1];
static lv_obj_t *indicators[KCT_SDCARD_TEST_COUNT];
static lv_obj_t *card_label;
static lv_obj_t *card_detail;
static lv_obj_t *unmount_label;
static lv_obj_t *count_label;
static lv_obj_t *result_label;
static lv_obj_t *detail_label;
static kct_guition_sdcard_command button_commands[] =
{
    KCT_SDCARD_WRITE_1, KCT_SDCARD_WRITE_2, KCT_SDCARD_WRITE_3,
    KCT_SDCARD_WRITE_4, KCT_SDCARD_WRITE_5, KCT_SDCARD_WRITE_6,
    KCT_SDCARD_MOUNT, KCT_SDCARD_UNMOUNT
};

/// @brief Check the selected board, display, touch and SD-card wiring before hardware startup.
static esp_err_t kct_guition_sdcard_validate_profile(void)
{
    const kct_device_configuration_active_profiles *profiles = kct_device_configuration_get_profiles();
    const kct_device_configuration_identity display_identity = kct_device_configuration_get_display_identity();
    const kct_device_configuration_identity mcu_identity = kct_device_configuration_get_mcu_board_identity();

    if(profiles == NULL || profiles->display == NULL || profiles->mcu_board == NULL ||
        display_identity.device_id == NULL || mcu_identity.device_id == NULL ||
        strcmp(display_identity.device_id, "guition_jc4827w543c") != 0 ||
        strcmp(mcu_identity.device_id, "guition_jc4827w543c") != 0 || profiles->display->display_qspi_host != 1u ||
        profiles->mcu_board->sd_card_spi_host != KCT_MCU_DEVELOPMENT_DEVICES_SD_CARD_SPI_HOST_SPI3 ||
        kct_device_configuration_check_active_peripherals(profiles, true, false, false, NULL) !=
            KCT_DEVICE_CONFIGURATION_VALID)
    {
        return ESP_ERR_INVALID_STATE;
    }

    kct_display_with_mcu_devices_configuration configuration = {0};
    esp_err_t error = kct_display_with_mcu_devices_get_build_configuration(&configuration);
    if(error != ESP_OK)
    {
        return error;
    }

    if(configuration.controller != KCT_DISPLAY_WITH_MCU_DEVICES_CONTROLLER_NV3041A ||
        configuration.bus != KCT_DISPLAY_WITH_MCU_DEVICES_BUS_QSPI || configuration.panel_width_pixels != 480u ||
        configuration.panel_height_pixels != 272u ||
        configuration.rotation != KCT_DISPLAY_WITH_MCU_DEVICES_ROTATION_ZERO)
    {
        return ESP_ERR_INVALID_STATE;
    }

    return kct_display_with_mcu_devices_validate_configuration(&configuration);
}

/// @brief Keep a pressed contact until GT911 reports new data or a release.
static void kct_guition_sdcard_read_touch(lv_indev_t *input, lv_indev_data_t *data)
{
    (void)input;
    kct_touch_controllers_point point = {0};
    size_t count = 0u;
    bool fresh = false;
    const esp_err_t error = kct_touch_controllers_gt911_read_fresh_points(&session.touch_display.touch_device, &point,
        1u, &count, &fresh, 20);

    if(error != ESP_OK && recovery.touch_errors == 0u)
    {
        ESP_LOGW(tag, "GT911 read failed; retrying without stopping the GUI: %s", esp_err_to_name(error));
    }
    else if(error == ESP_OK && recovery.touch_errors != 0u)
    {
        ESP_LOGI(tag, "GT911 responding again");
    }

    // Do not copy an input failure into graphics.last_error. That is a sticky flush error
    // which would otherwise prevent all future LVGL processing.
    kct_guition_sdcard_touch_sample(&recovery, error == ESP_OK, fresh, count != 0u && point.is_pressed);
    if(error == ESP_OK && fresh && recovery.pressed)
    {
        touch_point.x = point.x_position;
        touch_point.y = point.y_position;
    }

    data->point = touch_point;
    data->state = recovery.pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

/// @brief The SD worker is the sole owner of the mounted storage instance.
static void kct_guition_sdcard_worker(void *argument)
{
    (void)argument;
    kct_guition_sdcard_state state = KCT_SDCARD_UNMOUNTED;
    for(;;)
    {
        kct_guition_sdcard_command command;
        if(xQueueReceive(commands, &command, portMAX_DELAY) != pdTRUE)
        {
            continue;
        }

        const int64_t start = esp_timer_get_time();
        kct_guition_sdcard_result result = kct_guition_sdcard_execute(&storage, state, command);
        result.elapsed_ms = (uint32_t)((esp_timer_get_time() - start) / 1000);
        state = result.state;
        (void)xQueueSend(results, &result, portMAX_DELAY);

        if(command == KCT_SDCARD_STOP)
        {
            vTaskDelete(NULL);
            return;
        }
    }
}

static lv_obj_t *kct_guition_sdcard_panel(lv_obj_t *parent, int x, int y, int width, int height, uint32_t colour,
    bool clickable)
{
    lv_obj_t *object = clickable ? lv_button_create(parent) : lv_obj_create(parent);
    lv_obj_remove_style_all(object);
    lv_obj_set_scrollable(object, false);
    lv_obj_set_clickable(object, clickable);
    lv_obj_set_style_pad_all(object, 0, 0);
    lv_obj_set_pos(object, x, y);
    lv_obj_set_size(object, width, height);
    lv_obj_set_style_bg_opa(object, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(object, lv_color_hex(colour), 0);
    lv_obj_set_style_radius(object, 8, 0);

    return object;
}

static lv_obj_t *kct_guition_sdcard_label(lv_obj_t *parent, int x, int y, const char *text, const lv_font_t *font,
    uint32_t colour)
{
    lv_obj_t *object = lv_label_create(parent);
    lv_obj_set_clickable(object, false);
    lv_obj_set_style_text_font(object, font, 0);
    lv_obj_set_style_text_color(object, lv_color_hex(colour), 0);
    lv_obj_set_pos(object, x, y);
    lv_label_set_text(object, text);

    return object;
}

/// @brief Render the logical card state and prevent conflicting or concurrent requests.
static void kct_guition_sdcard_refresh(void)
{
    const char *state_text = "UNMOUNTED";
    const char *state_detail = "Insert a FAT card, then mount.";
    uint32_t state_colour = KCT_SDCARD_MUTED;

    if(card_state == KCT_SDCARD_MOUNTED)
    {
        state_text = "MOUNTED";
        state_detail = "/sdcard  |  SPI3";
        state_colour = KCT_SDCARD_GREEN;
    }
    else if(card_state == KCT_SDCARD_CLEANUP_REQUIRED)
    {
        state_text = "CLEANUP NEEDED";
        state_detail = "Retry cleanup, then mount.";
        state_colour = KCT_SDCARD_AMBER;
    }
    if(busy && active_command == KCT_SDCARD_MOUNT)
    {
        state_text = "MOUNTING...";
        state_detail = "Checking filesystem";
        state_colour = KCT_SDCARD_AMBER;
    }
    else if(busy && active_command == KCT_SDCARD_UNMOUNT)
    {
        state_text = "UNMOUNTING...";
        state_detail = "Releasing filesystem / SPI";
        state_colour = KCT_SDCARD_AMBER;
    }
    lv_label_set_text(card_label, state_text);
    lv_obj_set_style_text_color(card_label, lv_color_hex(state_colour), 0);
    lv_label_set_text(card_detail, state_detail);
    lv_label_set_text(unmount_label, card_state == KCT_SDCARD_CLEANUP_REQUIRED ? "RETRY" : "UNMOUNT");

    unsigned int passed = 0u;
    for(unsigned int index = 0u; index <= KCT_SDCARD_UNMOUNT; index++)
    {
        const bool enabled = !busy && kct_guition_sdcard_can_execute(card_state, button_commands[index]);
        uint32_t colour = enabled ? 0x294851u : KCT_SDCARD_PANEL;
        lv_obj_set_clickable(buttons[index], enabled);
        if(index < KCT_SDCARD_TEST_COUNT)
        {
            const char *status = card_state == KCT_SDCARD_MOUNTED ? "READY" : "--";
            uint32_t indicator_colour = KCT_SDCARD_MUTED;
            switch(test_status[index])
            {
                case KCT_SDCARD_RUNNING:
                    status = "BUSY";
                    indicator_colour = KCT_SDCARD_AMBER;
                    colour = 0x514735u;
                    break;
                case KCT_SDCARD_PASS:
                    status = "PASS";
                    indicator_colour = KCT_SDCARD_GREEN;
                    passed++;
                    break;
                case KCT_SDCARD_FAIL:
                    status = "FAIL";
                    indicator_colour = KCT_SDCARD_RED;
                    break;
                default:
                    break;
            }
            lv_label_set_text(indicators[index], status);
            lv_obj_set_style_text_color(indicators[index], lv_color_hex(indicator_colour), 0);
        }
        lv_obj_set_style_bg_color(buttons[index], lv_color_hex(colour), 0);
        lv_obj_set_style_opa(buttons[index],
            (enabled || (busy && index == (unsigned int)active_command) ||
                (index < KCT_SDCARD_TEST_COUNT && card_state == KCT_SDCARD_MOUNTED)) ?
                LV_OPA_COVER :
                LV_OPA_60,
            0);
    }

    lv_label_set_text_fmt(count_label, "%u / 6 passed", passed);
}

static void kct_guition_sdcard_clicked(lv_event_t *event)
{
    const kct_guition_sdcard_command command = *(const kct_guition_sdcard_command *)lv_event_get_user_data(event);

    if(busy || !kct_guition_sdcard_input_allowed(&recovery) || !kct_guition_sdcard_can_execute(card_state, command))
    {
        return;
    }

    if(xQueueSend(commands, &command, 0) != pdTRUE)
    {
        lv_label_set_text(result_label, "Request not queued");
        lv_label_set_text(detail_label, "Please try again.");
        result_colour = KCT_SDCARD_RED;
        lv_obj_set_style_text_color(result_label, lv_color_hex(result_colour), 0);
        return;
    }

    active_command = command;
    busy = true;
    if(command < KCT_SDCARD_MOUNT)
    {
        test_status[command] = KCT_SDCARD_RUNNING;
        lv_label_set_text_fmt(result_label, "Writing %s", kct_guition_sdcard_fixtures[command].filename);
        lv_label_set_text(detail_label, "Write, close and read back...");
    }
    else
    {
        lv_label_set_text(result_label, command == KCT_SDCARD_MOUNT ? "Mount requested" : "Unmount requested");
        lv_label_set_text(detail_label, "Wait for completion before removing card.");
    }
    result_colour = KCT_SDCARD_AMBER;
    lv_obj_set_style_text_color(result_label, lv_color_hex(result_colour), 0);
    kct_guition_sdcard_refresh();
}

static void kct_guition_sdcard_create_ui(void)
{
    lv_obj_t *screen = lv_screen_active();
    lv_obj_set_scrollable(screen, false);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(screen, lv_color_hex(KCT_SDCARD_BACKGROUND), 0);
    kct_guition_sdcard_label(screen, 12, 6, "SD CARD LAB", &lv_font_montserrat_20, KCT_SDCARD_TEXT);
    kct_guition_sdcard_label(screen, 356, 12, "SPI3 / FAT", &lv_font_montserrat_12, KCT_SDCARD_TEAL);

    lv_obj_t *status = kct_guition_sdcard_panel(screen, 10, 35, 460, 51, KCT_SDCARD_PANEL, false);
    card_label = kct_guition_sdcard_label(status, 10, 6, "UNMOUNTED", &lv_font_montserrat_14, KCT_SDCARD_MUTED);
    card_detail = kct_guition_sdcard_label(status, 10, 27, "", &lv_font_montserrat_12, KCT_SDCARD_MUTED);
    for(unsigned int index = KCT_SDCARD_MOUNT; index <= KCT_SDCARD_UNMOUNT; index++)
    {
        buttons[index] =
            kct_guition_sdcard_panel(status, 236 + (int)(index - KCT_SDCARD_MOUNT) * 105, 6, 99, 39, 0x294851u, true);
        lv_obj_t *label = kct_guition_sdcard_label(buttons[index], 0, 0,
            index == KCT_SDCARD_MOUNT ? "MOUNT" : "UNMOUNT", &lv_font_montserrat_12, KCT_SDCARD_TEXT);
        lv_obj_center(label);
        if(index == KCT_SDCARD_UNMOUNT)
        {
            unmount_label = label;
        }
        lv_obj_add_event_cb(buttons[index], kct_guition_sdcard_clicked, LV_EVENT_CLICKED, &button_commands[index]);
    }

    kct_guition_sdcard_label(screen, 12, 91, "Write + verify", &lv_font_montserrat_14, KCT_SDCARD_TEXT);
    count_label = kct_guition_sdcard_label(screen, 370, 93, "0 / 6 passed", &lv_font_montserrat_12, KCT_SDCARD_TEAL);

    for(unsigned int index = 0u; index < KCT_SDCARD_TEST_COUNT; index++)
    {
        const kct_guition_sdcard_fixture *fixture = &kct_guition_sdcard_fixtures[index];
        buttons[index] = kct_guition_sdcard_panel(screen, 10 + (int)(index % 3u) * 156, 111 + (int)(index / 3u) * 54,
            148, 49, KCT_SDCARD_PANEL, true);
        kct_guition_sdcard_label(buttons[index], 9, 5, fixture->size_label, &lv_font_montserrat_20, KCT_SDCARD_TEXT);
        indicators[index] =
            kct_guition_sdcard_label(buttons[index], 91, 10, "--", &lv_font_montserrat_12, KCT_SDCARD_MUTED);
        kct_guition_sdcard_label(buttons[index], 9, 31, fixture->filename, &lv_font_montserrat_12, KCT_SDCARD_MUTED);
        lv_obj_add_event_cb(buttons[index], kct_guition_sdcard_clicked, LV_EVENT_CLICKED, &button_commands[index]);
    }

    lv_obj_t *footer = kct_guition_sdcard_panel(screen, 10, 221, 460, 43, KCT_SDCARD_PANEL, false);
    result_label = kct_guition_sdcard_label(footer, 10, 4, saved_result, &lv_font_montserrat_14, result_colour);
    detail_label = kct_guition_sdcard_label(footer, 10, 23, saved_detail, &lv_font_montserrat_12, KCT_SDCARD_MUTED);

    kct_guition_sdcard_refresh();
}

static void kct_guition_sdcard_show_result(const kct_guition_sdcard_result *result)
{
    static const char *const stages[] = {"Mount", "Unmount", "Allocation", "Write", "Read", "Verify", "Command"};
    busy = false;
    card_state = result->state;

    if(result->command < KCT_SDCARD_MOUNT)
    {
        const kct_guition_sdcard_fixture *fixture = &kct_guition_sdcard_fixtures[result->command];
        if(card_state != KCT_SDCARD_MOUNTED)
        {
            // Results for an invalidated volume no longer describe a usable mounted card.
            memset(test_status, 0, sizeof(test_status));
        }
        test_status[result->command] = result->error == ESP_OK ? KCT_SDCARD_PASS : KCT_SDCARD_FAIL;
        lv_label_set_text_fmt(result_label, "%s  %s", result->error == ESP_OK ? "PASS" : "FAIL", fixture->filename);
        if(result->error == ESP_OK)
        {
            lv_label_set_text_fmt(detail_label, "%u bytes verified in %lu ms", (unsigned int)fixture->length,
                (unsigned long)result->elapsed_ms);
        }
    }
    else
    {
        // A mount attempt or cleanup retires results from the previous card.
        memset(test_status, 0, sizeof(test_status));
        if(result->error == ESP_OK)
        {
            lv_label_set_text(result_label,
                result->command == KCT_SDCARD_MOUNT ? "SD card mounted" : "SD card unmounted");
            lv_label_set_text_fmt(detail_label,
                result->command == KCT_SDCARD_MOUNT ? "Ready to write / verify  |  %lu ms" :
                                                      "Safe to remove  |  %lu ms",
                (unsigned long)result->elapsed_ms);
        }
        else
        {
            lv_label_set_text_fmt(result_label, "%s failed", stages[result->stage]);
        }
    }

    if(result->error != ESP_OK)
    {
        lv_label_set_text_fmt(detail_label, "%s: %s (0x%x)", stages[result->stage], esp_err_to_name(result->error),
            (unsigned int)result->error);
        ESP_LOGE(tag, "%s failed: %s", stages[result->stage], esp_err_to_name(result->error));
    }
    result_colour = result->error == ESP_OK ? KCT_SDCARD_GREEN : KCT_SDCARD_RED;
    lv_obj_set_style_text_color(result_label, lv_color_hex(result_colour), 0);
    kct_guition_sdcard_refresh();
}

/// @brief Retry only the display/touch session; never close the independently owned SD volume.
/// @details The queue and presentation state survive a graphics restart. Failed cleanup retains
/// ownership in the framework, so retry it before trying to initialise the hardware again.
static void kct_guition_sdcard_start_ui(bool restarting)
{
    const bool suppress_contact = recovery.suppress_contact || recovery.pressed;
    if(restarting)
    {
        // Copy the last message while its LVGL-owned text is still valid.
        (void)snprintf(saved_result, sizeof(saved_result), "%s", lv_label_get_text(result_label));
        (void)snprintf(saved_detail, sizeof(saved_detail), "%s", lv_label_get_text(detail_label));
        ESP_LOGW(tag, "Recovering display/touch session (SD worker remains active)");
        vTaskDelay(pdMS_TO_TICKS(250u));
    }

    for(;;)
    {
        esp_err_t error = ESP_OK;
        if(graphics.initialized)
        {
            error = kct_lvgl_system_deinitialize(&graphics);
        }
        if(error == ESP_OK)
        {
            error = kct_device_session_deinitialize(&session);
        }
        if(error == ESP_OK)
        {
            error = kct_device_session_initialize_from_build_profile(&session, false);
        }
        if(error == ESP_OK && session.touch_display.detected_touch_controller != KCT_TOUCH_CONTROLLERS_CONTROLLER_GT911)
        {
            error = ESP_ERR_NOT_SUPPORTED;
        }
        if(error == ESP_OK)
        {
            error = kct_lvgl_system_initialize_touch_display(&graphics, &session.touch_display);
        }
        if(error == ESP_OK)
        {
            recovery = (kct_guition_sdcard_recovery){.suppress_contact = suppress_contact};
            lv_indev_set_read_cb(graphics.lvgl_input, kct_guition_sdcard_read_touch);
            kct_guition_sdcard_create_ui();
            lv_obj_invalidate(lv_screen_active());
            return;
        }

        ESP_LOGW(tag, "Display/touch setup or cleanup failed; retrying: %s", esp_err_to_name(error));
        vTaskDelay(pdMS_TO_TICKS(500u));
    }
}

/// @brief Repair a failed synchronous flush by repainting the whole dashboard.
/// @note This application forces synchronous LVGL/QSPI transfers in CMake. Only the GUI
/// task calls this function, after the LVGL handler has returned and released its draw buffer.
static void kct_guition_sdcard_repaint(void)
{
    // The framework deliberately latches a failed flush. Clear that latch only at this
    // controlled recovery boundary and restore any display content skipped after the fault.
    graphics.last_error = ESP_OK;
    esp_err_t error = kct_touch_display_and_mcu_development_devices_set_backlight(&session.touch_display, true);
    if(error == ESP_OK)
    {
        lv_obj_invalidate(lv_screen_active());
        lv_refr_now(graphics.lvgl_display);
        error = graphics.last_error;
    }

    if(error == ESP_OK)
    {
        kct_guition_sdcard_draw_recovered(&recovery);
    }
    else
    {
        ESP_LOGW(tag, "Full repaint failed: %s", esp_err_to_name(error));
        kct_guition_sdcard_draw_failed(&recovery);
    }
}

void app_main(void)
{
    const esp_err_t error = kct_guition_sdcard_validate_profile();
    if(error != ESP_OK)
    {
        ESP_LOGE(tag, "Board profile rejected: %s", esp_err_to_name(error));
        return;
    }

    commands = xQueueCreate(1u, sizeof(kct_guition_sdcard_command));
    results = xQueueCreate(1u, sizeof(kct_guition_sdcard_result));
    if(commands == NULL || results == NULL ||
        xTaskCreate(kct_guition_sdcard_worker, "sdcard_worker", 6144u, NULL, 4u, NULL) != pdPASS)
    {
        ESP_LOGE(tag, "Unable to start storage worker");
        if(commands != NULL)
        {
            vQueueDelete(commands);
        }
        if(results != NULL)
        {
            vQueueDelete(results);
        }
        return;
    }

    kct_guition_sdcard_start_ui(false);
    int64_t last_idle_refresh = esp_timer_get_time();
    for(;;)
    {
        kct_guition_sdcard_result result;
        if(xQueueReceive(results, &result, 0) == pdTRUE)
        {
            kct_guition_sdcard_show_result(&result);
        }

        // Also restore panel contents periodically while awaiting card insertion. This does
        // not poll the card, mount a volume, or transfer any SD data.
        const int64_t now = esp_timer_get_time();
        if(!busy && card_state == KCT_SDCARD_UNMOUNTED && recovery.touch_errors == 0u && recovery.draw_errors == 0u &&
            !recovery.repaint && graphics.last_error == ESP_OK && now - last_idle_refresh >= 2000000)
        {
            last_idle_refresh = now;
            kct_guition_sdcard_repaint();
        }

        uint32_t delay_ms = 1u;
        const esp_err_t process_error = kct_lvgl_system_process(&graphics, &delay_ms);
        kct_guition_sdcard_input_cycle_complete(&recovery);
        if(process_error != ESP_OK && recovery.draw_errors == 0u)
        {
            ESP_LOGW(tag, "LVGL transfer failed; retrying: %s", esp_err_to_name(process_error));
            kct_guition_sdcard_draw_failed(&recovery);
        }

        if(recovery.draw_errors != 0u || (recovery.repaint && recovery.touch_errors == 0u))
        {
            if(!kct_guition_sdcard_restart_required(&recovery))
            {
                // Allow a short disturbance to settle before attempting a synchronous repaint.
                vTaskDelay(pdMS_TO_TICKS(100u));
                kct_guition_sdcard_repaint();
            }
        }
        if(kct_guition_sdcard_restart_required(&recovery))
        {
            kct_guition_sdcard_start_ui(true);
            last_idle_refresh = esp_timer_get_time();
        }

        vTaskDelay(pdMS_TO_TICKS(delay_ms));
    }
}

// End of file.
