///
/// @file kct_guition_lvgl_football.c
///
/// @brief LVGL football animation and touch controls for the Guition JC4827W543C.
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
#include "esp_memory_utils.h"

#include "kct_device_configuration.h"
#include "kct_device_session.h"
#include "kct_lvgl_system.h"
#include "kct_lvgl_system_fps_meter.h"
#include "kct_timers.h"
#include "kct_guition_football_scene.h"

extern const lv_image_dsc_t kct_guition_football_sprite;

static kct_device_session session;
static kct_lvgl_system graphics;
static kct_lvgl_system_fps_meter fps_meter;
static kct_guition_football_scene scene;
static lv_obj_t *ball_layer, *balls[KCT_FOOTBALL_MAX_COUNT];
static int16_t ball_x[KCT_FOOTBALL_MAX_COUNT], ball_y[KCT_FOOTBALL_MAX_COUNT];
static lv_obj_t *fps_label, *count_label, *minus_button, *plus_button;
static lv_point_t touch_point;
static bool touch_pressed, new_touch;
static esp_err_t touch_error = ESP_OK;
static esp_err_t ui_error = ESP_OK;
static uint64_t previous_frame_us;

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
        touch_configuration.i2c_address != 0x5du || touch_configuration.screen_width_pixels != KCT_FOOTBALL_WIDTH ||
        touch_configuration.screen_height_pixels != KCT_FOOTBALL_HEIGHT)
    {
        return ESP_ERR_INVALID_STATE;
    }
    return ESP_OK;
}

/// @brief A missing GT911 report does not mean that the finger was released.
static void kct_read_touch(lv_indev_t *input, lv_indev_data_t *data)
{
    (void)input;
    const bool was_pressed = touch_pressed;
    const uint8_t status_register[] = {0x81u, 0x4eu};
    uint8_t status = 0u;
    esp_err_t result = i2c_master_transmit_receive(session.touch_display.touch_i2c_device_handle, status_register,
        sizeof(status_register), &status, sizeof(status), 20);
    if(result == ESP_OK && (status & 0x80u) != 0u)
    {
        kct_touch_controllers_point points[5] = {0};
        size_t count = 0u;
        result = kct_device_session_read_touch_points(&session, points, sizeof(points) / sizeof(points[0]), &count);
        if(result == ESP_OK)
        {
            touch_pressed = false;
            for(size_t index = 0u; index < count; index++)
            {
                if(points[index].is_pressed)
                {
                    touch_point.x = points[index].x_position;
                    touch_point.y = points[index].y_position;
                    touch_pressed = true;
                    break;
                }
            }
        }
    }
    // Retain the last state during a failed read as well, to avoid a false second press.
    if(result != touch_error)
    {
        printf("Touch: %s\n", esp_err_to_name(result));
        touch_error = result;
    }
    new_touch = touch_pressed && !was_pressed;
    data->point = touch_point;
    data->state = touch_pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

/// @brief Count rendered refreshes, not individual drawing areas or timer callbacks.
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

/// @brief Remove theme spacing so the layout uses the original pixel coordinates.
static void kct_plain(lv_obj_t *object, int x, int y, int width, int height)
{
    lv_obj_remove_style_all(object);
    lv_obj_set_scrollable(object, false);
    lv_obj_set_pos(object, x, y);
    lv_obj_set_size(object, width, height);
    lv_obj_set_style_pad_all(object, 0, 0);
}

static void kct_background(lv_obj_t *object, uint32_t colour)
{
    lv_obj_set_style_bg_color(object, lv_color_hex(colour), 0);
    lv_obj_set_style_bg_opa(object, LV_OPA_COVER, 0);
}

static void kct_position_ball(size_t index)
{
    const kct_guition_football *ball = &scene.footballs[index];
    const int x = ball->x_position / KCT_FOOTBALL_POSITION_SCALE - KCT_FOOTBALL_RADIUS;
    const int y = ball->y_position / KCT_FOOTBALL_POSITION_SCALE - KCT_FOOTBALL_RADIUS;
    // LVGL invalidates the old and new bounds when an object's position changes.
    if(ball_x[index] != x || ball_y[index] != y)
    {
        lv_obj_set_pos(balls[index], x, y);
        ball_x[index] = (int16_t)x;
        ball_y[index] = (int16_t)y;
    }
}

static bool kct_create_ball(size_t index)
{
    lv_obj_t *image = lv_image_create(ball_layer);
    if(image == NULL)
        return false;
    lv_obj_remove_style_all(image);
    lv_obj_set_clickable(image, false);
    lv_obj_set_scrollable(image, false);
    lv_image_set_src(image, &kct_guition_football_sprite);
    lv_obj_set_size(image, KCT_FOOTBALL_DIAMETER, KCT_FOOTBALL_DIAMETER);
    balls[index] = image;
    ball_x[index] = -1;
    ball_y[index] = -1;
    kct_position_ball(index);
    return true;
}

static void kct_update_controls(void)
{
    lv_label_set_text_fmt(count_label, "BALLS: %u", (unsigned int)scene.football_count);
    if(scene.football_count == 0u)
        lv_obj_add_state(minus_button, LV_STATE_DISABLED);
    else
        lv_obj_remove_state(minus_button, LV_STATE_DISABLED);
    if(scene.football_count == KCT_FOOTBALL_MAX_COUNT)
        lv_obj_add_state(plus_button, LV_STATE_DISABLED);
    else
        lv_obj_remove_state(plus_button, LV_STATE_DISABLED);
}

/// @brief One press adds or removes one ball; a held button does not repeat.
static void kct_change_count(lv_event_t *event)
{
    if(ui_error != ESP_OK || !new_touch)
        return;
    new_touch = false;
    if(lv_event_get_target(event) == plus_button)
    {
        if(!kct_guition_football_scene_add(&scene))
            return;
        if(!kct_create_ball(scene.football_count - 1u))
        {
            // Keep the model consistent if LVGL cannot create another image.
            (void)kct_guition_football_scene_remove(&scene);
            ui_error = ESP_ERR_NO_MEM;
            return;
        }
    }
    else if(lv_event_get_target(event) == minus_button)
    {
        if(!kct_guition_football_scene_remove(&scene))
            return;
        lv_obj_delete(balls[scene.football_count]);
        balls[scene.football_count] = NULL;
    }
    kct_update_controls();
}

static lv_obj_t *kct_create_label(lv_obj_t *parent, const char *text)
{
    lv_obj_t *label = lv_label_create(parent);
    if(label == NULL)
        return NULL;
    lv_obj_set_clickable(label, false);
    lv_obj_set_style_text_color(label, lv_color_hex(0xffffff), 0);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_14, 0);
    lv_label_set_text(label, text);
    lv_obj_center(label);
    return label;
}

static lv_obj_t *kct_create_panel(lv_obj_t *parent, int x, int width, bool button)
{
    lv_obj_t *panel = button ? lv_button_create(parent) : lv_obj_create(parent);
    if(panel == NULL)
        return NULL;
    kct_plain(panel, x, 8, width, 40);
    kct_background(panel, button ? 0x29496b : 0x182018);
    lv_obj_set_style_border_color(panel, lv_color_hex(0xbdbebd), 0);
    lv_obj_set_style_border_width(panel, 2, 0);
    lv_obj_set_style_radius(panel, 4, 0);
    if(button)
    {
        lv_obj_set_clickable(panel, true);
        lv_obj_set_press_lock(panel, true);
        lv_obj_set_style_bg_color(panel, lv_color_hex(0x416f92), LV_STATE_PRESSED);
        lv_obj_set_style_bg_color(panel, lv_color_hex(0x424142), LV_STATE_DISABLED);
        lv_obj_add_event_cb(panel, kct_change_count, LV_EVENT_PRESSED, NULL);
    }
    else
    {
        lv_obj_set_clickable(panel, false);
    }
    return panel;
}

/// @brief Build the pitch, a transparent ball layer and the controls above it.
static esp_err_t kct_create_screen(void)
{
    lv_obj_t *screen = lv_display_get_screen_active(graphics.lvgl_display);
    if(screen == NULL)
        return ESP_ERR_INVALID_STATE;
    lv_obj_remove_style_all(screen);
    lv_obj_set_scrollable(screen, false);
    lv_obj_set_style_pad_all(screen, 0, 0);
    kct_background(screen, 0x107539);
    for(int x = 48; x < KCT_FOOTBALL_WIDTH; x += 96)
    {
        lv_obj_t *stripe = lv_obj_create(screen);
        if(stripe == NULL)
            return ESP_ERR_NO_MEM;
        kct_plain(stripe, x, 0, 48, KCT_FOOTBALL_HEIGHT);
        kct_background(stripe, 0x107131);
        lv_obj_set_clickable(stripe, false);
    }
    ball_layer = lv_obj_create(screen);
    if(ball_layer == NULL)
        return ESP_ERR_NO_MEM;
    kct_plain(ball_layer, 0, 0, KCT_FOOTBALL_WIDTH, KCT_FOOTBALL_HEIGHT);
    lv_obj_set_clickable(ball_layer, false);
    lv_obj_set_style_bg_opa(ball_layer, LV_OPA_TRANSP, 0);
    kct_guition_football_scene_initialize(&scene);
    if(!kct_create_ball(0u))
        return ESP_ERR_NO_MEM;

    lv_obj_t *fps_panel = kct_create_panel(screen, 8, 148, false);
    lv_obj_t *count_panel = kct_create_panel(screen, 164, 142, false);
    minus_button = kct_create_panel(screen, 368, 48, true);
    plus_button = kct_create_panel(screen, 424, 48, true);
    if(fps_panel == NULL || count_panel == NULL || minus_button == NULL || plus_button == NULL)
    {
        return ESP_ERR_NO_MEM;
    }
    fps_label = kct_create_label(fps_panel, "FPS: 0");
    count_label = kct_create_label(count_panel, "BALLS: 1");
    lv_obj_t *minus_label = kct_create_label(minus_button, "-");
    lv_obj_t *plus_label = kct_create_label(plus_button, "+");
    if(fps_label == NULL || count_label == NULL || minus_label == NULL || plus_label == NULL)
    {
        return ESP_ERR_NO_MEM;
    }
    lv_obj_set_style_text_font(minus_label, &lv_font_montserrat_24, 0);
    lv_obj_set_style_text_font(plus_label, &lv_font_montserrat_24, 0);
    kct_update_controls();
    return ESP_OK;
}

/// @brief Advance physics using real elapsed time, with the original 100 ms stall cap.
static void kct_animate(lv_timer_t *timer)
{
    (void)timer;
    const uint64_t now = kct_timer_now();
    const uint64_t elapsed = now >= previous_frame_us ? now - previous_frame_us : 0u;
    previous_frame_us = now;
    if(ui_error != ESP_OK || !kct_guition_football_scene_advance(&scene, elapsed))
        return;
    for(size_t index = 0u; index < scene.football_count; index++)
    {
        kct_position_ball(index);
    }
}

static esp_err_t kct_run(kct_timer *timer)
{
    for(;;)
    {
        kct_lvgl_system_fps_meter_begin(&fps_meter, (int64_t)kct_timer_now());
        uint32_t delay_ms = 1u;
        esp_err_t result = kct_lvgl_system_process_with_extended_delay(&graphics, &delay_ms);
        if(result != ESP_OK)
            return result;
        result = kct_lvgl_system_complete_flush(&graphics);
        if(result != ESP_OK)
            return result;
        if(ui_error != ESP_OK)
            return ui_error;
        if(kct_lvgl_system_fps_meter_finish(&fps_meter, (int64_t)kct_timer_now()))
        {
            lv_label_set_text_fmt(fps_label, "FPS: %" PRIu32, fps_meter.frames_per_second);
            printf("FPS: %" PRIu32 "; balls: %u\n", fps_meter.frames_per_second, (unsigned int)scene.football_count);
        }
        result = kct_timer_wait_until(timer, kct_timer_now() + (uint64_t)delay_ms * 1000u);
        if(result != ESP_OK)
            return result;
    }
}

/// @brief Keep the device session alive until LVGL has released its borrowed hardware.
void app_main(void)
{
    kct_timer *timer = NULL;
    lv_timer_t *animation = NULL;
    bool session_attempted = false;
    esp_err_t result = kct_guition_validate_profile();
    if(result == ESP_OK)
    {
        session_attempted = true;
        result = kct_device_session_initialize_from_build_profile(&session, false);
    }
    if(result == ESP_OK &&
        (session.touch_display.detected_touch_controller != KCT_TOUCH_CONTROLLERS_CONTROLLER_GT911 ||
            session.touch_display.detected_touch_i2c_address != 0x5du ||
            session.touch_display.touch_i2c_device_handle == NULL))
    {
        result = ESP_ERR_INVALID_STATE;
    }
    if(result == ESP_OK)
    {
        result = kct_lvgl_system_initialize_touch_display(&graphics, &session.touch_display);
    }
    if(result == ESP_OK)
        result = kct_timer_create(&timer, KCT_TIMER_ESP);
    if(result == ESP_OK)
    {
        lv_indev_set_read_cb(graphics.lvgl_input, kct_read_touch);
        lv_display_add_event_cb(graphics.lvgl_display, kct_refresh_event, LV_EVENT_REFR_START, NULL);
        lv_display_add_event_cb(graphics.lvgl_display, kct_refresh_event, LV_EVENT_RENDER_START, NULL);
        lv_display_add_event_cb(graphics.lvgl_display, kct_refresh_event, LV_EVENT_REFR_READY, NULL);
        result = kct_create_screen();
    }
    if(result == ESP_OK)
    {
        previous_frame_us = kct_timer_now();
        animation = lv_timer_create(kct_animate, 16u, NULL);
        if(animation == NULL)
            result = ESP_ERR_NO_MEM;
    }
    if(result == ESP_OK)
    {
        printf("LVGL draw buffer: %zu bytes in %s\n", graphics.draw_buffer_bytes,
            esp_ptr_external_ram(graphics.draw_buffer) ? "PSRAM" : "internal RAM");
        printf("Internal free: %zu; PSRAM free: %zu\n", heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
            heap_caps_get_free_size(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
        puts("LVGL football ready: tap + or - to change the number of balls.");
        result = kct_run(timer);
    }
    fprintf(stderr, "LVGL football stopped: %s\n", esp_err_to_name(result));
    if(animation != NULL)
        lv_timer_delete(animation);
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
            fprintf(stderr, "LVGL cleanup: %s\n", esp_err_to_name(cleanup));
            return;
        }
    }
    if(session_attempted)
    {
        const esp_err_t cleanup = kct_device_session_deinitialize(&session);
        if(cleanup != ESP_OK)
            fprintf(stderr, "Device session cleanup: %s\n", esp_err_to_name(cleanup));
    }
}

// End of file.
