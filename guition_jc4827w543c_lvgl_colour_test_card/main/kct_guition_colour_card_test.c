///
/// @file kct_guition_colour_card_test.c
///
/// @brief LVGL colour test card for the Guition JC4827W543C.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <string.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "kct_device_configuration.h"
#include "kct_display_with_mcu_devices.h"
#include "kct_framework_version.h"
#include "kct_lvgl_system.h"

#include "kct_guition_colour_card.h"

static const char *const tag = "kct_colour_card";
static kct_display_with_mcu_devices display = {0};
static kct_lvgl_system graphics = {0};
static char version_name[80];
static unsigned int completed_rows;

/// @brief Validate the exact board and native display geometry before allocating hardware.
static esp_err_t kct_guition_colour_card_validate_profile(void)
{
    const char *expected_device = "guition_jc4827w543c";
    const kct_device_configuration_identity display_identity = kct_device_configuration_get_display_identity();
    const kct_device_configuration_identity mcu_identity = kct_device_configuration_get_mcu_board_identity();

    if(display_identity.device_id == NULL || mcu_identity.device_id == NULL ||
        strcmp(display_identity.device_id, expected_device) != 0 ||
        strcmp(mcu_identity.device_id, expected_device) != 0)
    {
        return ESP_ERR_INVALID_STATE;
    }

    kct_display_with_mcu_devices_configuration configuration = {0};
    esp_err_t result = kct_display_with_mcu_devices_get_build_configuration(&configuration);
    if(result != ESP_OK)
    {
        return result;
    }

    const kct_device_configuration_active_profiles profiles = kct_device_configuration_get_profiles();
    if(configuration.controller != KCT_DISPLAY_WITH_MCU_DEVICES_CONTROLLER_NV3041A ||
        configuration.bus != KCT_DISPLAY_WITH_MCU_DEVICES_BUS_QSPI ||
        configuration.panel_width_pixels != KCT_COLOUR_CARD_WIDTH ||
        configuration.panel_height_pixels != KCT_COLOUR_CARD_HEIGHT ||
        configuration.rotation != KCT_DISPLAY_WITH_MCU_DEVICES_ROTATION_ZERO ||
        kct_device_configuration_check_active_peripherals(&profiles, false, false, false, NULL) !=
            KCT_DEVICE_CONFIGURATION_VALID)
    {
        return ESP_ERR_INVALID_STATE;
    }

    return kct_display_with_mcu_devices_validate_configuration(&configuration);
}

/// @brief Queue text directly on the active layer without creating caption widgets.
static void kct_guition_colour_card_caption(lv_layer_t *layer, const char *text, int x, int y, int width,
    lv_text_align_t align, const lv_font_t *font)
{
    // One synchronous draw buffer means the next strip starts at completed_rows.
    const int end = y + lv_font_get_line_height(font) - 1;
    const unsigned int rows = graphics.draw_buffer_bytes / (KCT_COLOUR_CARD_WIDTH * sizeof(uint16_t));
    if(end < (int)completed_rows || y >= (int)(completed_rows + rows))
        return;

    lv_draw_label_dsc_t label;
    lv_draw_label_dsc_init(&label);
    label.text = text;
    label.font = font;
    label.color = lv_color_white();
    label.align = align;
    const lv_area_t area = {.x1 = x, .y1 = y, .x2 = x + width - 1, .y2 = end};
    lv_draw_label(layer, &label, &area);
}

static void kct_guition_colour_card_captions(lv_event_t *event)
{
    static const char *const bars[] =
    {
        "WHITE", "YELLOW", "CYAN", "GREEN", "MAG.", "RED", "BLUE", "BLACK"
    };
    static const char *const ramps[] = {"R", "G", "B", "GRAY"};
    static const char *const details[] = {"1PX CHECK", "1PX H/V", "GEOMETRY", "NEAR B/W"};
    lv_layer_t *layer = lv_event_get_layer(event);
    const lv_font_t *font = &lv_font_montserrat_12;
    kct_guition_colour_card_caption(layer, "COLOUR TEST", 8, 5, 120, LV_TEXT_ALIGN_LEFT, &lv_font_montserrat_14);
    kct_guition_colour_card_caption(layer, version_name, 130, 6, KCT_COLOUR_CARD_WIDTH - 138, LV_TEXT_ALIGN_RIGHT,
        font);
    for(int i = 0; i < KCT_COLOUR_CARD_BAR_COUNT; ++i)
    {
        kct_guition_colour_card_caption(layer, bars[i], KCT_COLOUR_CARD_LEFT + i * KCT_COLOUR_CARD_BAR_WIDTH,
            KCT_COLOUR_CARD_BAR_Y + KCT_COLOUR_CARD_BAR_HEIGHT, KCT_COLOUR_CARD_BAR_WIDTH, LV_TEXT_ALIGN_CENTER, font);
    }
    for(int i = 0; i < 4; ++i)
    {
        kct_guition_colour_card_caption(layer, ramps[i], KCT_COLOUR_CARD_LEFT,
            KCT_COLOUR_CARD_RAMP_Y + i * KCT_COLOUR_CARD_RAMP_HEIGHT, KCT_COLOUR_CARD_RAMP_X - KCT_COLOUR_CARD_LEFT - 3,
            LV_TEXT_ALIGN_LEFT, font);
        kct_guition_colour_card_caption(layer, details[i], KCT_COLOUR_CARD_LEFT + i * KCT_COLOUR_CARD_DETAIL_PITCH,
            KCT_COLOUR_CARD_DETAIL_Y + KCT_COLOUR_CARD_DETAIL_HEIGHT + 1, KCT_COLOUR_CARD_DETAIL_WIDTH,
            LV_TEXT_ALIGN_CENTER, font);
    }
}

/// @brief Complete each packed LVGL strip in place before synchronous QSPI transmission.
static void kct_guition_colour_card_flush(lv_display_t *panel, const lv_area_t *area, uint8_t *data)
{
    if(graphics.last_error == ESP_OK)
    {
        // Only a full-screen invalidation in partial mode is supported.
        if(area->x1 != 0 || area->x2 != KCT_COLOUR_CARD_WIDTH - 1 || area->y1 != (int)completed_rows ||
            area->y2 < area->y1 || area->y2 >= KCT_COLOUR_CARD_HEIGHT || data != graphics.draw_buffer)
        {
            graphics.last_error = ESP_ERR_INVALID_STATE;
        }
        else
        {
            const unsigned int rows = area->y2 - area->y1 + 1;
            uint16_t *pixels = (uint16_t *)data;
            if(!kct_guition_colour_card_render(pixels, graphics.draw_buffer_bytes / sizeof(*pixels), completed_rows,
                   rows))
            {
                graphics.last_error = ESP_ERR_INVALID_SIZE;
            }
            else
            {
                graphics.last_error = kct_display_with_mcu_devices_draw_rgb565(&display, 0, area->y1, area->x2,
                    area->y2, pixels, rows * KCT_COLOUR_CARD_WIDTH);
                if(graphics.last_error == ESP_OK)
                    completed_rows += rows;
            }
        }
    }
    lv_display_flush_ready(panel);
}

static esp_err_t kct_guition_colour_card_show(void)
{
    const int length = kct_framework_version_format_name(version_name, sizeof(version_name));
    if(length < 0 || (size_t)length >= sizeof(version_name))
        return ESP_ERR_INVALID_SIZE;
    ESP_LOGI(tag, "%s", version_name);

    lv_obj_t *screen = lv_screen_active();
    if(!screen)
        return ESP_ERR_INVALID_STATE;
    lv_obj_remove_style_all(screen);
    lv_obj_set_scrollable(screen, false);
    lv_obj_set_style_bg_color(screen, lv_color_hex(0x101410u), 0); // RGB565 0x10a2
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    if(!lv_obj_add_event_cb(screen, kct_guition_colour_card_captions, LV_EVENT_DRAW_MAIN, NULL))
    {
        return ESP_ERR_NO_MEM;
    }
    lv_display_set_flush_cb(graphics.lvgl_display, kct_guition_colour_card_flush);
    for(int attempt = 0; attempt < 2; ++attempt)
    {
        if(attempt)
        {
            ESP_LOGW(tag, "Retrying complete frame: %s", esp_err_to_name(graphics.last_error));
            vTaskDelay(pdMS_TO_TICKS(100u));
        }
        completed_rows = 0;
        graphics.last_error = ESP_OK;
        lv_obj_invalidate(screen);
        lv_refr_now(graphics.lvgl_display);
        if(graphics.last_error == ESP_OK && completed_rows == KCT_COLOUR_CARD_HEIGHT)
            return ESP_OK;
        if(graphics.last_error == ESP_OK)
            graphics.last_error = ESP_ERR_INVALID_SIZE;
    }
    return graphics.last_error;
}

void app_main(void)
{
    esp_err_t result = kct_guition_colour_card_validate_profile();
    if(result == ESP_OK)
        result = kct_display_with_mcu_devices_initialize_from_build_profile(&display);
    if(result == ESP_OK)
        result = kct_lvgl_system_initialize(&graphics, &display, NULL, 16);
    if(result == ESP_OK)
        result = kct_guition_colour_card_show();

    // The NV3041A retains the frame. Release LVGL and the main task, leaving the panel powered.
    if(graphics.initialized)
    {
        const esp_err_t cleanup = kct_lvgl_system_deinitialize(&graphics);
        if(cleanup != ESP_OK)
        {
            ESP_LOGE(tag, "LVGL cleanup failed: %s", esp_err_to_name(cleanup));
            return;
        }
    }
    if(result == ESP_OK)
        return;
    ESP_LOGE(tag, "Colour test stopped: %s", esp_err_to_name(result));
    if(display.initialized || display.configuration_captured)
    {
        const esp_err_t cleanup = kct_display_with_mcu_devices_deinitialize(&display);
        if(cleanup != ESP_OK)
            ESP_LOGE(tag, "Display cleanup failed: %s", esp_err_to_name(cleanup));
    }
}

// End of file.
