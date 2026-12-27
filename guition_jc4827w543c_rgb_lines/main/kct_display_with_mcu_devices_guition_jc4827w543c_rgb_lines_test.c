///
/// @file kct_display_with_mcu_devices_guition_jc4827w543c_rgb_lines_test.c
///
/// @brief Draw repeating RGB565 horizontal lines on the Guition JC4827W543C.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "kct_device_configuration.h"
#include "kct_device_session.h"

// Keep the session alive so the completed image stays visible.
static kct_device_session session = {0};
static const uint16_t kct_guition_line_height_pixels = 8u;

/// @brief Verify the compiled profile before configuring any display GPIOs.
static esp_err_t kct_guition_validate_profile(void)
{
    const char *expected_device_id = "guition_jc4827w543c";
    kct_device_configuration_identity display_identity = kct_device_configuration_get_display_identity();
    kct_device_configuration_identity mcu_identity = kct_device_configuration_get_mcu_board_identity();

    if(display_identity.device_id == NULL || mcu_identity.device_id == NULL ||
        strcmp(display_identity.device_id, expected_device_id) != 0 ||
        strcmp(mcu_identity.device_id, expected_device_id) != 0)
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
        configuration.bus != KCT_DISPLAY_WITH_MCU_DEVICES_BUS_QSPI || configuration.panel_width_pixels != 480u ||
        configuration.panel_height_pixels != 272u ||
        configuration.rotation != KCT_DISPLAY_WITH_MCU_DEVICES_ROTATION_ZERO)
    {
        return ESP_ERR_INVALID_STATE;
    }

    return kct_display_with_mcu_devices_validate_configuration(&configuration);
}

/// @brief Fill every logical display row, cycling red, green and blue.
static esp_err_t kct_guition_draw_rgb_lines(kct_device_session *device_session)
{
    uint16_t width_pixels = 0u;
    uint16_t height_pixels = 0u;
    esp_err_t result = kct_touch_display_and_mcu_development_devices_get_dimensions(&device_session->touch_display,
        &width_pixels, &height_pixels);
    if(result != ESP_OK)
    {
        return result;
    }

    if(width_pixels != 480u || height_pixels != 272u)
    {
        return ESP_ERR_INVALID_STATE;
    }

    // Normal host-order RGB565. The display driver handles QSPI byte ordering.
    const uint16_t line_colours[] = {0xf800u, 0x07e0u, 0x001fu};
    const size_t colour_count = sizeof(line_colours) / sizeof(line_colours[0]);

    for(uint16_t row = 0u; row < height_pixels; row++)
    {
        size_t colour_index = (row / kct_guition_line_height_pixels) % colour_count;
        result = kct_touch_display_and_mcu_development_devices_fill_rectangle(&device_session->touch_display, 0u, row,
            (uint16_t)(width_pixels - 1u), row, line_colours[colour_index]);
        if(result != ESP_OK)
        {
            fprintf(stderr, "Display write failed at row %u: %s\n", (unsigned int)row, esp_err_to_name(result));
            return result;
        }

        // Allow the idle tasks to run during the sequence of small writes.
        if((row + 1u) % 16u == 0u)
        {
            vTaskDelay(1u);
        }
    }

    return ESP_OK;
}

/// @brief Run the hardware test and leave the completed image visible.
void app_main(void)
{
    printf("Guition JC4827W543C RGB horizontal lines test\n");

    esp_err_t result = kct_guition_validate_profile();
    if(result != ESP_OK)
    {
        fprintf(stderr, "FAIL: profile validation: %s\n", esp_err_to_name(result));
        return;
    }

    result = kct_device_session_initialize_from_build_profile(&session, false);
    if(result != ESP_OK)
    {
        fprintf(stderr, "FAIL: device session initialisation: %s\n", esp_err_to_name(result));
        // Startup may have acquired hardware before it failed.
        esp_err_t cleanup_result = kct_device_session_deinitialize(&session);
        if(cleanup_result != ESP_OK)
        {
            fprintf(stderr, "Device session cleanup failed: %s\n", esp_err_to_name(cleanup_result));
        }
        return;
    }

    result = kct_guition_draw_rgb_lines(&session);
    if(result != ESP_OK)
    {
        fprintf(stderr, "FAIL: RGB lines: %s\n", esp_err_to_name(result));
        esp_err_t cleanup_result = kct_device_session_deinitialize(&session);
        if(cleanup_result != ESP_OK)
        {
            fprintf(stderr, "Device session cleanup failed: %s\n", esp_err_to_name(cleanup_result));
        }
        return;
    }

    // No teardown on success: the panel must retain the image for inspection.
    printf("PASS: all 480 x 272 pixels written; visually verify RGB stripes.\n");
}

// End of file.
