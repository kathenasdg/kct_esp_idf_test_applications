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

#include "esp_heap_caps.h"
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
static uint16_t *card_pixels;
static lv_image_dsc_t card_image =
{
    .header =
    {
        .magic = LV_IMAGE_HEADER_MAGIC,
        .cf = LV_COLOR_FORMAT_RGB565,
        .w = KCT_COLOUR_CARD_WIDTH,
        .h = KCT_COLOUR_CARD_HEIGHT,
        .stride = KCT_COLOUR_CARD_WIDTH * sizeof(uint16_t)
    },
    .data_size = KCT_COLOUR_CARD_PIXELS * sizeof(uint16_t)
};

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

    if(configuration.controller != KCT_DISPLAY_WITH_MCU_DEVICES_CONTROLLER_NV3041A ||
        configuration.bus != KCT_DISPLAY_WITH_MCU_DEVICES_BUS_QSPI ||
        configuration.panel_width_pixels != KCT_COLOUR_CARD_WIDTH ||
        configuration.panel_height_pixels != KCT_COLOUR_CARD_HEIGHT ||
        configuration.rotation != KCT_DISPLAY_WITH_MCU_DEVICES_ROTATION_ZERO ||
        kct_device_configuration_check_active_peripherals(kct_device_configuration_get_profiles(),
            false, false, false, NULL) != KCT_DEVICE_CONFIGURATION_VALID)
    {
        return ESP_ERR_INVALID_STATE;
    }

    return kct_display_with_mcu_devices_validate_configuration(&configuration);
}

/// @brief Create an LVGL caption without touching any diagnostic pixel area.
static bool kct_guition_colour_card_label(lv_obj_t *parent, const char *text, int x, int y, int width,
    const lv_font_t *font, lv_text_align_t alignment)
{
    lv_obj_t *label = lv_label_create(parent);
    if(label == NULL)
    {
        return false;
    }

    lv_obj_set_clickable(label, false);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(0xffffffu), 0);
    lv_obj_set_style_text_align(label, alignment, 0);
    lv_obj_set_width(label, width);
    lv_obj_set_pos(label, x, y);
    lv_label_set_text(label, text);

    return true;
}

/// @brief Display the RGB565 image at native size and add LVGL text in the reserved margins.
static esp_err_t kct_guition_colour_card_create_ui(void)
{
    char version_name[80];
    const int length = kct_framework_version_format_name(version_name, sizeof(version_name));
    if(length < 0 || (size_t)length >= sizeof(version_name))
    {
        return ESP_ERR_INVALID_SIZE;
    }

    lv_obj_t *screen = lv_screen_active();
    if(screen == NULL)
    {
        return ESP_ERR_INVALID_STATE;
    }

    lv_obj_remove_style_all(screen);
    lv_obj_set_style_bg_color(screen, lv_color_hex(0x000000u), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(screen, 0, 0);
    lv_obj_set_scrollable(screen, false);

    lv_obj_t *image = lv_image_create(screen);
    if(image == NULL)
    {
        return ESP_ERR_NO_MEM;
    }

    lv_obj_remove_style_all(image);
    lv_obj_set_clickable(image, false);
    lv_image_set_src(image, &card_image);
    lv_obj_set_pos(image, 0, 0);
    lv_obj_set_size(image, KCT_COLOUR_CARD_WIDTH, KCT_COLOUR_CARD_HEIGHT);

    if(!kct_guition_colour_card_label(screen, "COLOUR TEST", 8, 5, 120,
            &lv_font_montserrat_14, LV_TEXT_ALIGN_LEFT) ||
        !kct_guition_colour_card_label(screen, version_name, 130, 6, KCT_COLOUR_CARD_WIDTH - 138,
            &lv_font_montserrat_12, LV_TEXT_ALIGN_RIGHT))
    {
        return ESP_ERR_NO_MEM;
    }

    static const char *const bar_labels[] =
    {
        "WHITE", "YELLOW", "CYAN", "GREEN", "MAG.", "RED", "BLUE", "BLACK"
    };
    for(unsigned int index = 0u; index < KCT_COLOUR_CARD_BAR_COUNT; index++)
    {
        if(!kct_guition_colour_card_label(screen, bar_labels[index],
                KCT_COLOUR_CARD_LEFT + (int)index * KCT_COLOUR_CARD_BAR_WIDTH,
                KCT_COLOUR_CARD_BAR_Y + KCT_COLOUR_CARD_BAR_HEIGHT,
                KCT_COLOUR_CARD_BAR_WIDTH, &lv_font_montserrat_12, LV_TEXT_ALIGN_CENTER))
        {
            return ESP_ERR_NO_MEM;
        }
    }

    static const char *const ramp_labels[] = {"R", "G", "B", "GRAY"};
    static const char *const detail_labels[] = {"1PX CHECK", "1PX H/V", "GEOMETRY", "NEAR B/W"};
    for(unsigned int index = 0u; index < 4u; index++)
    {
        if(!kct_guition_colour_card_label(screen, ramp_labels[index], KCT_COLOUR_CARD_LEFT,
                KCT_COLOUR_CARD_RAMP_Y + (int)index * KCT_COLOUR_CARD_RAMP_HEIGHT,
                KCT_COLOUR_CARD_RAMP_X - KCT_COLOUR_CARD_LEFT - 3,
                &lv_font_montserrat_12, LV_TEXT_ALIGN_LEFT) ||
            !kct_guition_colour_card_label(screen, detail_labels[index],
                KCT_COLOUR_CARD_LEFT + (int)index * KCT_COLOUR_CARD_DETAIL_PITCH,
                KCT_COLOUR_CARD_DETAIL_Y + KCT_COLOUR_CARD_DETAIL_HEIGHT + 1,
                KCT_COLOUR_CARD_DETAIL_WIDTH, &lv_font_montserrat_12, LV_TEXT_ALIGN_CENTER))
        {
            return ESP_ERR_NO_MEM;
        }
    }

    ESP_LOGI(tag, "%s", version_name);

    return ESP_OK;
}

void app_main(void)
{
    esp_err_t result = kct_guition_colour_card_validate_profile();
    if(result != ESP_OK)
    {
        ESP_LOGE(tag, "Board profile rejected: %s", esp_err_to_name(result));
        return;
    }

    result = kct_display_with_mcu_devices_initialize_from_build_profile(&display);
    if(result == ESP_OK)
    {
        // Retain one immutable, native RGB565 card in PSRAM and leave internal DMA memory
        // to the KCT display driver. No image file, SD card or asset decoder is needed.
        card_pixels = heap_caps_malloc(KCT_COLOUR_CARD_PIXELS * sizeof(*card_pixels),
            MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if(card_pixels == NULL)
        {
            result = ESP_ERR_NO_MEM;
        }
        else if(!kct_guition_colour_card_render(card_pixels, KCT_COLOUR_CARD_PIXELS))
        {
            result = ESP_ERR_INVALID_SIZE;
        }
        else
        {
            card_image.data = (const uint8_t *)card_pixels;
            result = kct_lvgl_system_initialize_display(&graphics, &display);
        }
    }

    if(result == ESP_OK)
    {
        result = kct_guition_colour_card_create_ui();
    }

    while(result == ESP_OK)
    {
        uint32_t delay_ms = 1u;
        result = kct_lvgl_system_process_with_extended_delay(&graphics, &delay_ms);
        if(result != ESP_OK && graphics.last_error != ESP_OK)
        {
            // Synchronous transfers are selected in CMake; retry one complete frame after
            // a reported flush fault rather than leaving part of the card undrawn.
            ESP_LOGW(tag, "Display refresh failed; retrying: %s", esp_err_to_name(result));
            vTaskDelay(pdMS_TO_TICKS(100u));
            graphics.last_error = ESP_OK;
            lv_obj_invalidate(lv_screen_active());
            lv_refr_now(graphics.lvgl_display);
            result = graphics.last_error;
        }

        vTaskDelay(pdMS_TO_TICKS(delay_ms));
    }

    ESP_LOGE(tag, "Colour test stopped: %s", esp_err_to_name(result));
    if(graphics.initialized)
    {
        const esp_err_t cleanup = kct_lvgl_system_deinitialize(&graphics);
        if(cleanup != ESP_OK)
        {
            // LVGL may still borrow the diagnostic buffer; do not release it prematurely.
            ESP_LOGE(tag, "LVGL cleanup failed: %s", esp_err_to_name(cleanup));
            return;
        }
    }
    if(card_pixels != NULL)
    {
        heap_caps_free(card_pixels);
        card_pixels = NULL;
        card_image.data = NULL;
    }
    if(display.initialized || display.configuration_captured)
    {
        const esp_err_t cleanup = kct_display_with_mcu_devices_deinitialize(&display);
        if(cleanup != ESP_OK)
        {
            ESP_LOGE(tag, "Display cleanup failed: %s", esp_err_to_name(cleanup));
        }
    }
}

// End of file.
