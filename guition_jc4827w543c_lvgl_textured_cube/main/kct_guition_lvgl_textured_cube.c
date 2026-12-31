///
/// @file kct_guition_lvgl_textured_cube.c
///
/// @brief Guition JC4827W543C LVGL textured cube and two touch rotation sliders.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#include "driver/i2c_master.h"
#include "esp_err.h"
#include "esp_heap_caps.h"

#include "kct_device_configuration.h"
#include "kct_touch_display_and_mcu_development_devices.h"
#include "kct_lvgl_system.h"
#include "kct_lvgl_system_fps_meter.h"
#include "kct_timers.h"

#include "kct_guition_cube.h"

enum
{
    SCREEN_WIDTH = 480,
    SCREEN_HEIGHT = 272,
    INITIAL_YAW = 30,
    INITIAL_PITCH = 24
};

static kct_touch_display_and_mcu_development_devices touch_display;
static kct_lvgl_system graphics;
static kct_lvgl_system_fps_meter fps_meter;
static uint16_t *cube_pixels;
static lv_obj_t *canvas, *fps_label, *yaw_slider, *pitch_slider;
static int16_t last_yaw = INITIAL_YAW, last_pitch = INITIAL_PITCH;
static lv_point_t last_touch;
static bool touch_pressed;

/// @brief Verify the board, orientation and touch profile before configuring GPIOs.
static esp_err_t kct_validate_profile(void)
{
    const char *expected = "guition_jc4827w543c";
    const kct_device_configuration_identity display = kct_device_configuration_get_display_identity();
    const kct_device_configuration_identity mcu = kct_device_configuration_get_mcu_board_identity();
    if(display.device_id == NULL || mcu.device_id == NULL || strcmp(display.device_id, expected) != 0 ||
        strcmp(mcu.device_id, expected) != 0)
    {
        return ESP_ERR_INVALID_STATE;
    }

    kct_display_with_mcu_devices_configuration configuration = {0};
    esp_err_t result = kct_display_with_mcu_devices_get_build_configuration(&configuration);
    if(result != ESP_OK)
        return result;
    const kct_device_configuration_active_profiles profiles = kct_device_configuration_get_profiles();
    if(configuration.controller != KCT_DISPLAY_WITH_MCU_DEVICES_CONTROLLER_NV3041A ||
        configuration.bus != KCT_DISPLAY_WITH_MCU_DEVICES_BUS_QSPI ||
        configuration.panel_width_pixels != SCREEN_WIDTH || configuration.panel_height_pixels != SCREEN_HEIGHT ||
        configuration.rotation != KCT_DISPLAY_WITH_MCU_DEVICES_ROTATION_ZERO ||
        kct_device_configuration_check_active_peripherals(&profiles, false, false, false, NULL) !=
            KCT_DEVICE_CONFIGURATION_VALID)
    {
        return ESP_ERR_INVALID_STATE;
    }
    result = kct_display_with_mcu_devices_validate_configuration(&configuration);
    if(result != ESP_OK)
        return result;

    kct_touch_controllers_build_configuration touch = {0};
    result = kct_touch_controllers_get_build_configuration(&touch);
    if(result != ESP_OK)
        return result;
    if(touch.controller != KCT_TOUCH_CONTROLLERS_CONTROLLER_GT911 || touch.i2c_address != 0x5du ||
        touch.screen_width_pixels != SCREEN_WIDTH || touch.screen_height_pixels != SCREEN_HEIGHT)
    {
        return ESP_ERR_INVALID_STATE;
    }
    return ESP_OK;
}

/// @brief Preserve the held GT911 contact between reports so sliders can be dragged smoothly.
static void kct_read_touch(lv_indev_t *input, lv_indev_data_t *data)
{
    (void)input;
    const uint8_t status_register[] = {0x81u, 0x4eu};
    uint8_t status = 0u;
    esp_err_t result = i2c_master_transmit_receive(touch_display.touch_i2c_device_handle, status_register,
        sizeof(status_register), &status, sizeof(status), 20);
    if(result == ESP_OK && (status & 0x80u) != 0u)
    {
        kct_touch_controllers_point points[5] = {0};
        size_t count = 0u;

        result = kct_touch_display_and_mcu_development_devices_read_touch_points(&touch_display, points,
            sizeof(points) / sizeof(points[0]), &count);
        if(result == ESP_OK)
        {
            touch_pressed = false;
            for(size_t i = 0; i < count && i < sizeof(points) / sizeof(points[0]); ++i)
            {
                if(!points[i].is_pressed)
                    continue;
                last_touch.x = points[i].x_position < SCREEN_WIDTH ? points[i].x_position : SCREEN_WIDTH - 1;
                last_touch.y = points[i].y_position < SCREEN_HEIGHT ? points[i].y_position : SCREEN_HEIGHT - 1;
                touch_pressed = true;
                break;
            }
        }
    }
    // A bus failure is different from a valid report with no contact.
    if(result != ESP_OK)
        touch_pressed = false;
    data->point = last_touch;
    data->state = touch_pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

/// @brief Count completed rendered refreshes, not LVGL timer iterations or flush areas.
static void kct_refresh_event(lv_event_t *event)
{
    switch(lv_event_get_code(event))
    {
        case LV_EVENT_REFR_START:
            kct_lvgl_system_fps_meter_refresh_started(&fps_meter);
            break;
        case LV_EVENT_RENDER_START:
            kct_lvgl_system_fps_meter_render_started(&fps_meter);
            break;
        case LV_EVENT_REFR_READY:
            kct_lvgl_system_fps_meter_refresh_finished(&fps_meter);
            break;
        default:
            break;
    }
}

/// @brief Re-render only when either slider value has actually changed.
static esp_err_t kct_update_cube(void)
{
    const int16_t yaw = (int16_t)lv_slider_get_value(yaw_slider);
    const int16_t pitch = (int16_t)lv_slider_get_value(pitch_slider);
    if(yaw == last_yaw && pitch == last_pitch)
        return ESP_OK;

    if(!kct_guition_cube_render(cube_pixels, KCT_CUBE_PIXELS, kct_guition_cube_texture, KCT_CUBE_TEXTURE_PIXELS, yaw,
           pitch))
    {
        return ESP_ERR_INVALID_STATE;
    }
    last_yaw = yaw;
    last_pitch = pitch;
    lv_obj_invalidate(canvas);
    return ESP_OK;
}

static lv_obj_t *kct_label(lv_obj_t *parent, const char *caption, int x, int y)
{
    lv_obj_t *label = lv_label_create(parent);
    if(label == NULL)
        return NULL;
    lv_obj_set_style_text_font(label, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(0xe4cf9eu), 0);
    lv_obj_set_pos(label, x, y);
    lv_label_set_text(label, caption);
    return label;
}

static lv_obj_t *kct_slider(lv_obj_t *parent, int x, int y, int w, int h, int initial)
{
    lv_obj_t *slider = lv_slider_create(parent);
    if(slider == NULL)
        return NULL;

    lv_obj_remove_style_all(slider);
    lv_obj_set_pos(slider, x, y);
    lv_obj_set_size(slider, w, h);
    lv_obj_set_style_radius(slider, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    lv_obj_set_style_bg_color(slider, lv_color_hex(0x35414du), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(slider, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(slider, LV_RADIUS_CIRCLE, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(slider, lv_color_hex(0x9e701fu), LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(slider, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_radius(slider, LV_RADIUS_CIRCLE, LV_PART_KNOB);
    lv_obj_set_style_bg_color(slider, lv_color_hex(0xe4b54fu), LV_PART_KNOB);
    lv_obj_set_style_bg_opa(slider, LV_OPA_COVER, LV_PART_KNOB);
    lv_obj_set_style_pad_all(slider, 8, LV_PART_KNOB);
    lv_slider_set_range(slider, -180, 180);
    lv_slider_set_value(slider, initial, LV_ANIM_OFF);
    return slider;
}

static esp_err_t kct_create_ui(void)
{
    lv_obj_t *screen = lv_screen_active();
    if(screen == NULL)
        return ESP_ERR_INVALID_STATE;

    lv_obj_remove_style_all(screen);
    // RGB888 equivalent of the renderer's RGB565 background (0x1083).
    lv_obj_set_style_bg_color(screen, lv_color_hex(0x101018u), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_set_scrollable(screen, false);

    // One aligned, tightly packed RGB565 canvas. Reject incompatible stride settings safely.
    if(lv_draw_buf_width_to_stride(KCT_CUBE_SIZE, LV_COLOR_FORMAT_RGB565) != KCT_CUBE_SIZE * sizeof(*cube_pixels))
    {
        return ESP_ERR_INVALID_SIZE;
    }
    cube_pixels =
        heap_caps_aligned_alloc(64u, KCT_CUBE_PIXELS * sizeof(*cube_pixels), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if(cube_pixels == NULL)
        return ESP_ERR_NO_MEM;

    canvas = lv_canvas_create(screen);
    if(canvas == NULL)
        return ESP_ERR_NO_MEM;
    lv_canvas_set_buffer(canvas, cube_pixels, KCT_CUBE_SIZE, KCT_CUBE_SIZE, LV_COLOR_FORMAT_RGB565);
    lv_draw_buf_t *draw = lv_canvas_get_draw_buf(canvas);
    if(draw == NULL || draw->data != (uint8_t *)cube_pixels)
        return ESP_ERR_INVALID_STATE;

    if(!kct_guition_cube_render(cube_pixels, KCT_CUBE_PIXELS, kct_guition_cube_texture, KCT_CUBE_TEXTURE_PIXELS,
           last_yaw, last_pitch))
    {
        return ESP_ERR_INVALID_STATE;
    }
    lv_obj_set_pos(canvas, 112, 8);
    lv_obj_set_clickable(canvas, false);
    lv_obj_invalidate(canvas);

    fps_label = kct_label(screen, "FPS: 0", 10, 8);
    yaw_slider = kct_slider(screen, 25, 233, 394, 12, INITIAL_YAW);
    pitch_slider = kct_slider(screen, 450, 43, 12, 170, INITIAL_PITCH);
    if(fps_label == NULL || yaw_slider == NULL || pitch_slider == NULL || kct_label(screen, "LEFT", 12, 253) == NULL ||
        kct_label(screen, "RIGHT", 376, 253) == NULL || kct_label(screen, "UP", 446, 9) == NULL ||
        kct_label(screen, "DOWN", 431, 236) == NULL)
    {
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

static esp_err_t kct_run(kct_timer *timer)
{
    for(;;)
    {
        // LVGL may report several touch changes in one processing call. Draw at most once
        // for those changes, and never write the canvas while the previous flush is active.
        esp_err_t result = kct_update_cube();
        if(result != ESP_OK)
            return result;
        kct_lvgl_system_fps_meter_begin(&fps_meter, (int64_t)kct_timer_now());
        uint32_t delay_ms = 1u;
        result = kct_lvgl_system_process_with_extended_delay(&graphics, &delay_ms);
        if(result != ESP_OK)
            return result;
        result = kct_lvgl_system_complete_flush(&graphics);
        if(result != ESP_OK)
            return result;
        if(kct_lvgl_system_fps_meter_finish(&fps_meter, (int64_t)kct_timer_now()))
        {
            lv_label_set_text_fmt(fps_label, "FPS: %" PRIu32, fps_meter.frames_per_second);
        }
        result = kct_timer_wait_until(timer, kct_timer_now() + (uint64_t)delay_ms * 1000u);
        if(result != ESP_OK)
            return result;
    }
}

void app_main(void)
{
    kct_timer *timer = NULL;
    bool hardware_attempted = false;
    esp_err_t result = kct_validate_profile();
    if(result == ESP_OK)
    {
        hardware_attempted = true;
        result = kct_touch_display_and_mcu_development_devices_initialize_from_build_profile(&touch_display);
    }
    if(result == ESP_OK &&
        (touch_display.detected_touch_controller != KCT_TOUCH_CONTROLLERS_CONTROLLER_GT911 ||
            touch_display.detected_touch_i2c_address != 0x5du || touch_display.touch_i2c_device_handle == NULL))
    {
        result = ESP_ERR_INVALID_STATE;
    }
    if(result == ESP_OK)
        result = kct_lvgl_system_initialize_touch_display(&graphics, &touch_display);
    if(result == ESP_OK)
        result = kct_timer_create(&timer, KCT_TIMER_ESP);
    if(result == ESP_OK)
    {
        lv_indev_set_read_cb(graphics.lvgl_input, kct_read_touch);
        lv_display_add_event_cb(graphics.lvgl_display, kct_refresh_event, LV_EVENT_REFR_START, NULL);
        lv_display_add_event_cb(graphics.lvgl_display, kct_refresh_event, LV_EVENT_RENDER_START, NULL);
        lv_display_add_event_cb(graphics.lvgl_display, kct_refresh_event, LV_EVENT_REFR_READY, NULL);
        result = kct_create_ui();
    }
    if(result == ESP_OK)
    {
        puts("LVGL textured cube ready.");
        result = kct_run(timer);
    }
    fprintf(stderr, "LVGL textured cube stopped: %s\n", esp_err_to_name(result));

    if(timer != NULL)
    {
        const esp_err_t cleanup = kct_timer_delete(&timer);
        if(cleanup != ESP_OK)
            fprintf(stderr, "Timer cleanup: %s\n", esp_err_to_name(cleanup));
    }
    if(graphics.initialized)
    {
        const esp_err_t cleanup = kct_lvgl_system_deinitialize(&graphics);
        if(cleanup != ESP_OK)
        {
            // The LVGL canvas and borrowed hardware may still be in use. Keep them alive.
            fprintf(stderr, "LVGL cleanup: %s\n", esp_err_to_name(cleanup));
            return;
        }
    }
    heap_caps_free(cube_pixels);
    cube_pixels = NULL;
    if(hardware_attempted)
    {
        const esp_err_t cleanup = kct_touch_display_and_mcu_development_devices_deinitialize(&touch_display);
        if(cleanup != ESP_OK)
            fprintf(stderr, "Touch display cleanup: %s\n", esp_err_to_name(cleanup));
    }
}

// End of file.
