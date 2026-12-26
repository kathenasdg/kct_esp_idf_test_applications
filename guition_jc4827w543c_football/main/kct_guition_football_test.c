///
/// @file kct_guition_football_test.c
///
/// @brief Exercise the Guition NV3041A display, GT911 touch and hardware-backed timing.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <stdio.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_err.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "driver/i2c_master.h"

#include "kct_timers.h"
#include "kct_device_configuration.h"
#include "kct_device_session.h"
#include "kct_guition_football_scene.h"

static kct_device_session session = {0};
static kct_guition_football_scene scene = {0};
static uint16_t *render_pixels;

static const uint64_t frame_period_microseconds = 16667u;
static const uint64_t touch_period_microseconds = 20000u;

/// @brief Verify the compiled profile before configuring any display GPIOs.
static esp_err_t kct_guition_validate_profile(void)
{
    const char *expected_device_id = "guition_jc4827w543c";
    kct_device_configuration_identity display_identity =
        kct_device_configuration_get_display_identity();
    kct_device_configuration_identity mcu_identity =
        kct_device_configuration_get_mcu_board_identity();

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
        configuration.bus != KCT_DISPLAY_WITH_MCU_DEVICES_BUS_QSPI ||
        configuration.panel_width_pixels != KCT_FOOTBALL_WIDTH ||
        configuration.panel_height_pixels != KCT_FOOTBALL_HEIGHT ||
        configuration.rotation != KCT_DISPLAY_WITH_MCU_DEVICES_ROTATION_ZERO)
    {
        return ESP_ERR_INVALID_STATE;
    }

    result = kct_display_with_mcu_devices_validate_configuration(&configuration);
    if(result != ESP_OK)
    {
        return result;
    }

    kct_touch_controllers_build_configuration touch_configuration = {0};
    result = kct_touch_controllers_get_build_configuration(&touch_configuration);
    if(result != ESP_OK)
    {
        return result;
    }

    if(touch_configuration.controller != KCT_TOUCH_CONTROLLERS_CONTROLLER_GT911 ||
        touch_configuration.i2c_address != 0x5du ||
        touch_configuration.screen_width_pixels != KCT_FOOTBALL_WIDTH ||
        touch_configuration.screen_height_pixels != KCT_FOOTBALL_HEIGHT)
    {
        return ESP_ERR_INVALID_STATE;
    }

    return ESP_OK;
}

/// @brief Transfer changed tiles through the composite controller's synchronous RGB565 API.
static esp_err_t kct_guition_football_flush(void)
{
    kct_guition_football_rectangle rectangle = {0};
    while(kct_guition_football_scene_next_dirty(&scene, &rectangle))
    {
        const size_t pixel_count = (size_t)(rectangle.x_end - rectangle.x_start) *
            (size_t)(rectangle.y_end - rectangle.y_start);
        if(!kct_guition_football_scene_render(&scene, &rectangle, render_pixels,
            KCT_FOOTBALL_BUFFER_PIXELS))
        {
            return ESP_ERR_INVALID_SIZE;
        }

        // The KCT display API uses inclusive end coordinates and host-order RGB565.
        esp_err_t result = kct_touch_display_and_mcu_development_devices_draw_rgb565(&session.touch_display,
            (uint16_t)rectangle.x_start, (uint16_t)rectangle.y_start,
            (uint16_t)(rectangle.x_end - 1), (uint16_t)(rectangle.y_end - 1),
            render_pixels, pixel_count);
        if(result != ESP_OK)
        {
            return result;
        }

        kct_guition_football_scene_clear_dirty(&scene, &rectangle);
    }

    return ESP_OK;
}

/// @brief Poll only fresh GT911 reports; an absent report is not a finger release.
static esp_err_t kct_guition_football_poll_touch(void)
{
    // The existing GT911 decoder returns ESP_OK with zero points for both a fresh
    // release and an unready status. Peek at its data-ready flag first, without
    // acknowledging it; the composite read API still decodes and acknowledges.
    // Borrow the registered handle only for this non-destructive status read.
    const uint8_t status_register[] = {0x81u, 0x4eu};
    const uint8_t ready_mask = 0x80u;
    uint8_t status = 0u;
    esp_err_t result = i2c_master_transmit_receive(session.touch_display.touch_i2c_device_handle,
        status_register, sizeof(status_register), &status, sizeof(status), 20);
    if(result != ESP_OK || (status & ready_mask) == 0u)
    {
        return result;
    }

    kct_touch_controllers_point points[5] = {0};
    size_t point_count = 0u;
    result = kct_device_session_read_touch_points(&session, points,
        sizeof(points) / sizeof(points[0]), &point_count);
    if(result != ESP_OK)
    {
        return result;
    }

    for(size_t index = 0u; index < point_count; index++)
    {
        if(points[index].is_pressed)
        {
            kct_guition_football_scene_touch(&scene, true, points[index].x_position,
                points[index].y_position);

            return ESP_OK;
        }
    }
    kct_guition_football_scene_touch(&scene, false, 0u, 0u);

    return ESP_OK;
}

/// @brief Use ESP Timer's hardware-backed timebase for physics, FPS and task deadlines.
static esp_err_t kct_guition_football_run(kct_timer *timer)
{
    uint64_t now_microseconds = (uint64_t)esp_timer_get_time();
    kct_guition_football_scene_initialize(&scene, now_microseconds);
    esp_err_t result = kct_guition_football_flush();
    if(result != ESP_OK)
    {
        return result;
    }

    // Exclude the initial full-screen paint from the measured animation interval.
    now_microseconds = (uint64_t)esp_timer_get_time();
    scene.fps_start_microseconds = now_microseconds;
    uint64_t previous_frame_microseconds = now_microseconds;
    uint64_t next_frame_microseconds = now_microseconds + frame_period_microseconds;
    uint64_t next_touch_microseconds = now_microseconds;
    esp_err_t previous_touch_result = ESP_OK;
    printf("Football test running: tap + or - to change the sprite count.\n");

    for(;;)
    {
        now_microseconds = (uint64_t)esp_timer_get_time();
        if(now_microseconds >= next_touch_microseconds) {
            result = kct_guition_football_poll_touch();
            if(result != previous_touch_result)
            {
                if(result == ESP_OK)
                {
                    printf("Touch communication recovered.\n");
                }
                else
                {
                    fprintf(stderr, "Touch read failed: %s\n", esp_err_to_name(result));
                }

                previous_touch_result = result;
            }

            now_microseconds = (uint64_t)esp_timer_get_time();
            next_touch_microseconds = kct_timer_next_deadline(
                next_touch_microseconds, now_microseconds, touch_period_microseconds);
        }

        if(now_microseconds >= next_frame_microseconds)
        {
            const uint64_t elapsed_microseconds = now_microseconds - previous_frame_microseconds;
            previous_frame_microseconds = now_microseconds;
            next_frame_microseconds = kct_timer_next_deadline(
                next_frame_microseconds, now_microseconds, frame_period_microseconds);
            const bool animation_changed = kct_guition_football_scene_advance(&scene,
                elapsed_microseconds);
            result = kct_guition_football_flush();
            if(result != ESP_OK)
            {
                return result;
            }

            if(animation_changed)
            {
                kct_guition_football_scene_frame_completed(&scene);
            }

            // Timestamp after the transfer, not before drawing, so FPS is measured throughput.
            now_microseconds = (uint64_t)esp_timer_get_time();
            if(kct_guition_football_scene_update_fps(&scene, now_microseconds))
            {
                printf("FPS: %u; footballs: %u\n", (unsigned int)scene.frames_per_second,
                    (unsigned int)scene.football_count);
            }
        }

        // Wait for the next frame or touch poll. Yield if rendering has overrun.
        const uint64_t deadline = next_frame_microseconds < next_touch_microseconds ?
            next_frame_microseconds : next_touch_microseconds;
        if(deadline <= kct_timer_now())
        {
            vTaskDelay(1u);
        }
        else
        {
            result = kct_timer_wait_until(timer, deadline);
            if(result != ESP_OK) return result;
        }
    }
}

/// @brief Report any teardown errors separately from the original failure.
static void kct_guition_football_cleanup(void)
{
    // The synchronous display call has finished using the source pixels.
    heap_caps_free(render_pixels);
    render_pixels = NULL;
    esp_err_t result = kct_device_session_deinitialize(&session);
    if(result != ESP_OK)
    {
        fprintf(stderr, "Device session cleanup failed: %s\n", esp_err_to_name(result));
    }
}

/// @brief Validate the profiles, start the device session and run continuously.
void app_main(void)
{
    printf("Guition JC4827W543C bouncing football hardware test\n");
    esp_err_t result = kct_guition_validate_profile();
    if(result != ESP_OK)
    {
        fprintf(stderr, "FAIL: profile validation: %s\n", esp_err_to_name(result));
        return;
    }

    // The renderer uses PSRAM; the display driver owns separate DMA buffers.
    const size_t render_bytes = (size_t)KCT_FOOTBALL_BUFFER_PIXELS * sizeof(*render_pixels);
    printf("Before render allocation: internal free: %zu; PSRAM free: %zu\n",
        heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
        heap_caps_get_free_size(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    render_pixels = heap_caps_malloc(render_bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if(render_pixels == NULL)
    {
        fprintf(stderr, "FAIL: unable to allocate %zu bytes of PSRAM for rendering.\n", render_bytes);
        return;
    }

    printf("Render buffer: %zu bytes in PSRAM; internal free: %zu; PSRAM free: %zu\n",
        render_bytes, heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
        heap_caps_get_free_size(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    result = kct_device_session_initialize_from_build_profile(&session, false);
    if(result != ESP_OK)
    {
        fprintf(stderr, "FAIL: device session initialisation: %s\n", esp_err_to_name(result));
        kct_guition_football_cleanup();
        return;
    }

    uint16_t width_pixels = 0u;
    uint16_t height_pixels = 0u;
    result = kct_touch_display_and_mcu_development_devices_get_dimensions(&session.touch_display,
        &width_pixels, &height_pixels);
    if(result != ESP_OK || width_pixels != KCT_FOOTBALL_WIDTH || height_pixels != KCT_FOOTBALL_HEIGHT)
    {
        fprintf(stderr, "FAIL: unexpected display dimensions: %u x %u (%s)\n",
            (unsigned int)width_pixels, (unsigned int)height_pixels, esp_err_to_name(result));
        kct_guition_football_cleanup();

        return;
    }

    if(session.touch_display.detected_touch_controller != KCT_TOUCH_CONTROLLERS_CONTROLLER_GT911 ||
        session.touch_display.detected_touch_i2c_address != 0x5du ||
        session.touch_display.touch_i2c_device_handle == NULL)
    {
        fprintf(stderr, "FAIL: unexpected touch controller or address.\n");
        kct_guition_football_cleanup();
        return;
    }

    kct_timer *timer = NULL;
    result = kct_timer_create(&timer, KCT_TIMER_ESP);
    if(result == ESP_OK)
    {
        result = kct_guition_football_run(timer);
    }

    const esp_err_t timer_cleanup = kct_timer_delete(&timer);
    if(timer_cleanup != ESP_OK)
    {
        fprintf(stderr, "Timer cleanup failed: %s\n", esp_err_to_name(timer_cleanup));
    }
    fprintf(stderr, "FAIL: animation or timer: %s\n", esp_err_to_name(result));

    kct_guition_football_cleanup();
}

// End of file.
