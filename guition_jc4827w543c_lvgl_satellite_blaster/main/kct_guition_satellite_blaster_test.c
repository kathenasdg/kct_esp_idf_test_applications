///
/// @file kct_guition_satellite_blaster_test.c
///
/// @brief Satellite Blaster LVGL arcade interface for the Guition JC4827W543C.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <stdio.h>
#include <string.h>

#include "esp_err.h"
#include "esp_heap_caps.h"

#include "kct_device_configuration.h"
#include "kct_device_session.h"
#include "kct_lvgl_system.h"
#include "kct_timers.h"

#include "kct_guition_satellite_blaster_audio.h"
#include "kct_guition_satellite_blaster_art.h"
#include "kct_guition_satellite_blaster_game.h"

static kct_device_session session = {0};
static kct_lvgl_system graphics = {0};
static kct_guition_satellite_blaster_game game = {0};
static lv_point_t touch_point = {0};
static bool touch_pressed;
static bool suppress_contact;
static unsigned held_controls, pending_controls;
static lv_obj_t *flight_buttons[KCT_SATELLITE_BUTTONS];
static lv_obj_t *mute_label;
static kct_satellite_sound_command sound;
static bool muted;

static void kct_satellite_publish_audio(void)
{
    sound.muted = muted || game.phase == KCT_SATELLITE_PAUSE;
    sound.engine =
        game.phase == KCT_SATELLITE_PLAY && (game.controls & (KCT_SATELLITE_FORWARD | KCT_SATELLITE_REVERSE)) != 0;
    kct_satellite_audio_submit(&sound);
}

/// @brief Validate the compiled profiles before touching the display GPIOs.
static esp_err_t kct_guition_satellite_blaster_validate_profile(void)
{
    const char *expected = "guition_jc4827w543c";
    const kct_device_configuration_identity display = kct_device_configuration_get_display_identity();
    const kct_device_configuration_identity mcu = kct_device_configuration_get_mcu_board_identity();
    if(display.device_id == NULL || mcu.device_id == NULL || strcmp(display.device_id, expected) != 0 ||
        strcmp(mcu.device_id, expected) != 0)
    {
        return ESP_ERR_INVALID_STATE;
    }

    kct_display_with_mcu_devices_configuration panel = {0};
    esp_err_t error = kct_display_with_mcu_devices_get_build_configuration(&panel);
    if(error != ESP_OK)
    {
        return error;
    }
    if(panel.controller != KCT_DISPLAY_WITH_MCU_DEVICES_CONTROLLER_NV3041A ||
        panel.bus != KCT_DISPLAY_WITH_MCU_DEVICES_BUS_QSPI || panel.panel_width_pixels != KCT_SATELLITE_WIDTH ||
        panel.panel_height_pixels != 272 || panel.rotation != KCT_DISPLAY_WITH_MCU_DEVICES_ROTATION_ZERO)
    {
        return ESP_ERR_INVALID_STATE;
    }
    error = kct_display_with_mcu_devices_validate_configuration(&panel);
    if(error != ESP_OK)
    {
        return error;
    }

    kct_touch_controllers_build_configuration touch = {0};
    error = kct_touch_controllers_get_build_configuration(&touch);
    if(error != ESP_OK)
    {
        return error;
    }
    return touch.controller == KCT_TOUCH_CONTROLLERS_CONTROLLER_GT911 && touch.i2c_address == 0x5du &&
            touch.screen_width_pixels == KCT_SATELLITE_WIDTH && touch.screen_height_pixels == 272 ?
        ESP_OK :
        ESP_ERR_INVALID_STATE;
}

/// @brief Preserve valid reports, and suppress interrupted contacts after I2C errors.
static void kct_guition_satellite_blaster_read_touch(lv_indev_t *input, lv_indev_data_t *data)
{
    (void)input;
    kct_touch_controllers_point points[5] = {0};
    size_t count = 0u;
    bool fresh = false;
    const esp_err_t error = kct_touch_controllers_gt911_read_fresh_points(&session.touch_display.touch_device, points,
        5u, &count, &fresh, 20);
    if(error != ESP_OK)
    {
        if(!suppress_contact)
        {
            fprintf(stderr, "Satellite Blaster: GT911 read failed: %s; retrying.\n", esp_err_to_name(error));
        }
        suppress_contact = true;
        held_controls = pending_controls = 0;
        touch_pressed = false;
    }
    else if(fresh)
    {
        if(!count)
            suppress_contact = false;
        unsigned controls = 0;
        touch_pressed = false;
        for(size_t i = 0; !suppress_contact && i < count && i < 5; ++i)
        {
            if(!points[i].is_pressed)
                continue;
            const int x = points[i].x_position;
            const int y = points[i].y_position;
            if(game.phase == KCT_SATELLITE_PLAY && y >= 32)
            {
                controls |= kct_satellite_contact(x, y);
            }
            else if(!touch_pressed)
            {
                touch_point.x = x;
                touch_point.y = y;
                touch_pressed = true;
            }
        }
        pending_controls |= controls & ~held_controls;
        held_controls = controls;
    }

    data->point = touch_point;
    data->state = touch_pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

static lv_obj_t *kct_guition_satellite_blaster_label(lv_obj_t *parent, int x, int y, const char *text,
    const lv_font_t *font, uint32_t colour)
{
    lv_obj_t *label = lv_label_create(parent);
    if(label != NULL)
    {
        lv_obj_set_pos(label, x, y);
        lv_obj_set_style_text_font(label, font, 0);
        lv_obj_set_style_text_color(label, lv_color_hex(colour), 0);
        lv_obj_set_clickable(label, false);
        lv_label_set_text(label, text);
    }
    return label;
}

static void kct_guition_satellite_blaster_text(lv_obj_t *label, const char *value)
{
    if(strcmp(lv_label_get_text(label), value) != 0)
    {
        lv_label_set_text(label, value);
    }
}

static uint16_t *background_pixels;
static lv_obj_t *canvas;
static lv_obj_t *header;
static lv_obj_t *level_label;
static lv_obj_t *quota_label;
static lv_obj_t *shield_label;
static lv_obj_t *score_label;
static lv_obj_t *pause_button;
static lv_obj_t *card;
static lv_obj_t *heading;
static lv_obj_t *subtitle;
static lv_obj_t *hint;
static lv_obj_t *action_label;
static uint64_t last_frame;
static uint32_t remainder;
static int sky_level = -1;

static void kct_satellite_refresh(void)
{
    char text[64];
    const kct_satellite_sector *sector = &kct_satellite_sectors[game.level];
    if(sky_level != game.level)
    {
        sky_level = game.level;
        kct_satellite_sky(background_pixels, game.level);
        lv_obj_set_style_text_color(level_label, lv_color_hex(sector->colour), 0);
    }
    uint16_t *frame = background_pixels + KCT_SATELLITE_PIXELS;
    kct_satellite_render(frame, background_pixels, &game);
    lv_obj_invalidate(canvas);
    const bool playing = game.phase == KCT_SATELLITE_PLAY;
    const bool title = game.phase == KCT_SATELLITE_TITLE;
    lv_obj_set_hidden(card, playing);
    for(int i = 0; i < KCT_SATELLITE_BUTTONS; ++i)
    {
        lv_obj_set_hidden(flight_buttons[i], !playing);
        if(game.controls & kct_satellite_buttons[i].mask)
            lv_obj_add_state(flight_buttons[i], LV_STATE_PRESSED);
        else
            lv_obj_remove_state(flight_buttons[i], LV_STATE_PRESSED);
    }
    kct_guition_satellite_blaster_text(mute_label,
        !kct_satellite_audio_available() ? "NO SND" : (muted ? "UNMUTE" : "MUTE"));
    lv_obj_set_hidden(header, title);
    lv_obj_set_hidden(pause_button, !playing);
    snprintf(text, sizeof(text), "LV %d/5", game.level + 1);
    kct_guition_satellite_blaster_text(level_label, text);
    snprintf(text, sizeof(text), "%02d/%02d", game.cleared, sector->quota);
    kct_guition_satellite_blaster_text(quota_label, text);
    snprintf(text, sizeof(text), "SHIELD %d", game.shields);
    kct_guition_satellite_blaster_text(shield_label, text);
    snprintf(text, sizeof(text), "%06d", game.score);
    kct_guition_satellite_blaster_text(score_label, text);
    if(playing)
        return;

    static const char *const titles[] = {"SATELLITE", "", "PAUSED", "CLEAR!", "SHIP LOST", "VICTORY"};
    static const char *const actions[] = {"LAUNCH", "", "RESUME", "NEXT LEVEL", "RETRY", "PLAY AGAIN"};
    kct_guition_satellite_blaster_text(heading, titles[game.phase]);
    kct_guition_satellite_blaster_text(action_label, actions[game.phase]);
    if(title)
    {
        kct_guition_satellite_blaster_text(subtitle, "B L A S T E R");
        kct_guition_satellite_blaster_text(hint, "Rotate, thrust and fire.\nClear all 70 satellites!");
    }
    else
    {
        snprintf(text, sizeof(text), "%s  /  %06d", sector->name, game.score);
        kct_guition_satellite_blaster_text(subtitle, text);
        if(game.phase == KCT_SATELLITE_CLEAR)
        {
            const kct_satellite_sector *next = &kct_satellite_sectors[game.level + 1];
            snprintf(text, sizeof(text), "Next up: %s\nClear %d satellites", next->name, next->quota);
        }
        else
        {
            snprintf(text, sizeof(text), "%s",
                game.phase == KCT_SATELLITE_PAUSE ?
                    "Hold FIRE for rapid shots.\nFWD and REV control thrust." :
                    (game.phase == KCT_SATELLITE_WON ? "70 satellites cleared.\nAll five orbits are clean!" :
                                                       "Shields depleted.\nLaunch again from level 1."));
        }
        kct_guition_satellite_blaster_text(hint, text);
    }
}

static void kct_satellite_button_event(lv_event_t *event)
{
    if(suppress_contact)
        return;
    if(lv_event_get_target(event) == lv_obj_get_parent(mute_label))
    {
        muted = !muted;
        kct_satellite_publish_audio();
        kct_satellite_refresh();
        return;
    }
    const bool launch = game.phase != KCT_SATELLITE_PLAY && game.phase != KCT_SATELLITE_PAUSE;
    held_controls = pending_controls = 0;
    suppress_contact = touch_pressed;
    kct_satellite_action(&game);
    if(launch)
    {
        ++sound.cues;
        sound.descending = false;
    }
    kct_satellite_publish_audio();
    last_frame = kct_timer_now();
    remainder = 0;
    kct_satellite_refresh();
}

static lv_obj_t *kct_satellite_button(lv_obj_t *parent, int x, int y, int w, int h, const char *caption)
{
    lv_obj_t *button = lv_button_create(parent);
    if(button == NULL)
        return NULL;
    lv_obj_remove_style_all(button);
    lv_obj_set_pos(button, x, y);
    lv_obj_set_size(button, w, h);
    lv_obj_set_style_radius(button, 10, 0);
    lv_obj_set_style_bg_opa(button, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x55f4e0), 0);
    lv_obj_set_style_bg_grad_color(button, lv_color_hex(0x1bbbe8), 0);
    lv_obj_set_style_bg_grad_dir(button, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_color(button, lv_color_hex(0xffdb5e), LV_STATE_PRESSED);
    lv_obj_set_style_border_width(button, 1, 0);
    lv_obj_set_style_border_color(button, lv_color_hex(0xbcffff), 0);
    if(h <= 30 || parent == card)
        lv_obj_add_event_cb(button, kct_satellite_button_event, LV_EVENT_CLICKED, NULL);
    lv_obj_t *label = kct_guition_satellite_blaster_label(button, 0, 0, caption, &lv_font_montserrat_14, 0x051637);
    if(label != NULL)
        lv_obj_center(label);
    return label;
}

static lv_obj_t *kct_satellite_caption(int y, const char *text, const lv_font_t *font, uint32_t colour)
{
    lv_obj_t *label = kct_guition_satellite_blaster_label(card, 0, y, text, font, colour);
    if(label != NULL)
    {
        lv_obj_set_width(label, 270);
        lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    }
    return label;
}

static esp_err_t kct_guition_satellite_blaster_create_screen(void)
{
    lv_obj_t *screen = lv_screen_active();
    if(screen == NULL)
        return ESP_ERR_INVALID_STATE;
    lv_obj_remove_style_all(screen);
    lv_obj_set_scrollable(screen, false);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(screen, lv_color_hex(0x050a20), 0);
    canvas = lv_canvas_create(screen);
    if(canvas == NULL)
        return ESP_ERR_NO_MEM;
    lv_canvas_set_buffer(canvas, background_pixels + KCT_SATELLITE_PIXELS, KCT_SATELLITE_WIDTH, KCT_SATELLITE_HEIGHT,
        LV_COLOR_FORMAT_RGB565);
    lv_obj_set_pos(canvas, 0, 32);
    lv_obj_set_clickable(canvas, false);
    lv_obj_set_scrollable(canvas, false);
    header = lv_obj_create(screen);
    if(header == NULL)
        return ESP_ERR_NO_MEM;
    lv_obj_remove_style_all(header);
    lv_obj_set_size(header, 480, 32);
    lv_obj_set_scrollable(header, false);
    level_label = kct_guition_satellite_blaster_label(header, 91, 8, "", &lv_font_montserrat_14, 0x50ffff);
    quota_label = kct_guition_satellite_blaster_label(header, 151, 8, "", &lv_font_montserrat_14, 0xf6f9ff);
    shield_label = kct_guition_satellite_blaster_label(header, 231, 8, "", &lv_font_montserrat_14, 0xff8599);
    score_label = kct_guition_satellite_blaster_label(header, 316, 4, "", &lv_font_montserrat_20, 0xffdb65);
    lv_obj_t *pause_label = kct_satellite_button(header, 399, 1, 78, 30, "PAUSE");
    if(!level_label || !quota_label || !shield_label || !score_label || !pause_label)
        return ESP_ERR_NO_MEM;
    pause_button = lv_obj_get_parent(pause_label);
    mute_label = kct_satellite_button(screen, 3, 1, 81, 30, "MUTE");
    if(!mute_label)
        return ESP_ERR_NO_MEM;
    lv_obj_set_style_radius(lv_obj_get_parent(mute_label), 15, 0);
    for(int i = 0; i < KCT_SATELLITE_BUTTONS; ++i)
    {
        const kct_satellite_control *control = &kct_satellite_buttons[i];
        lv_obj_t *label =
            kct_satellite_button(screen, control->x, control->y, control->width, control->height, control->caption);
        if(!label)
            return ESP_ERR_NO_MEM;
        lv_obj_t *button = lv_obj_get_parent(label);
        flight_buttons[i] = button;
        // The input callback handles concurrent contacts across these buttons.
        lv_obj_set_clickable(button, false);
        lv_obj_set_style_radius(button, control->height / 2, 0);
        const bool fire = control->mask == KCT_SATELLITE_FIRE;
        const bool turn = (control->mask & (KCT_SATELLITE_LEFT | KCT_SATELLITE_RIGHT)) != 0;
        lv_obj_set_style_text_font(label, fire ? &lv_font_montserrat_20 : &lv_font_montserrat_12, 0);
        lv_obj_set_style_bg_color(button, lv_color_hex(fire ? 0xffdc65 : turn ? 0xd6b8ff : 0x76fff2), 0);
        lv_obj_set_style_bg_grad_color(button, lv_color_hex(fire ? 0xff526d : turn ? 0x9583ff : 0x24b8e8), 0);
        lv_obj_set_style_bg_grad_color(button, lv_color_hex(0xffedab), LV_STATE_PRESSED);
        lv_obj_set_style_bg_color(button, lv_color_hex(0xffffff), LV_STATE_PRESSED);
        lv_obj_set_style_border_color(button, lv_color_hex(fire ? 0xffefbd : 0xd0faff), 0);
    }
    card = lv_obj_create(screen);
    if(!card)
        return ESP_ERR_NO_MEM;
    lv_obj_remove_style_all(card);
    lv_obj_set_scrollable(card, false);
    lv_obj_set_pos(card, 104, 41);
    lv_obj_set_size(card, 272, 212);
    lv_obj_set_style_radius(card, 21, 0);
    lv_obj_set_style_bg_opa(card, 232, 0);
    lv_obj_set_style_bg_color(card, lv_color_hex(0x16163c), 0);
    lv_obj_set_style_bg_grad_color(card, lv_color_hex(0x080e27), 0);
    lv_obj_set_style_bg_grad_dir(card, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_border_width(card, 1, 0);
    lv_obj_set_style_border_color(card, lv_color_hex(0x6064b3), 0);
    heading = kct_satellite_caption(10, "", &lv_font_montserrat_36, 0xf1fcff);
    subtitle = kct_satellite_caption(54, "", &lv_font_montserrat_20, 0xffae49);
    hint = kct_satellite_caption(91, "", &lv_font_montserrat_14, 0xd7e8ff);
    action_label = kct_satellite_button(card, 42, 147, 186, 46, "LAUNCH");
    if(!heading || !subtitle || !hint || !action_label)
        return ESP_ERR_NO_MEM;
    kct_satellite_refresh();
    return ESP_OK;
}

static void kct_guition_satellite_blaster_animate(lv_timer_t *timer)
{
    (void)timer;
    if(game.phase != KCT_SATELLITE_PLAY)
        return;
    const uint64_t now = kct_timer_now();
    const uint64_t elapsed = now - last_frame;
    last_frame = now;
    remainder += (uint32_t)(elapsed > 100000u ? 100000u : elapsed);
    const uint32_t shots = game.shots;
    const uint32_t impacts = game.impacts;
    while(remainder >= 10000u)
    {
        kct_satellite_step(&game, held_controls | pending_controls);
        pending_controls = 0;
        remainder -= 10000u;
    }
    sound.shots += game.shots - shots;
    sound.bursts += game.impacts - impacts;
    if(game.phase != KCT_SATELLITE_PLAY)
    {
        ++sound.cues;
        sound.descending = game.phase == KCT_SATELLITE_LOST;
        suppress_contact = held_controls != 0;
        held_controls = pending_controls = 0;
    }
    kct_satellite_publish_audio();
    kct_satellite_refresh();
}

static esp_err_t kct_guition_satellite_blaster_run(kct_timer *timer)
{
    for(;;)
    {
        uint32_t delay = 1u;
        esp_err_t error = kct_lvgl_system_process_with_extended_delay(&graphics, &delay);
        if(error != ESP_OK)
        {
            return error;
        }
        error = kct_lvgl_system_complete_flush(&graphics);
        if(error != ESP_OK)
        {
            return error;
        }
        error = kct_timer_wait_until(timer, kct_timer_now() + (uint64_t)delay * 1000u);
        if(error != ESP_OK)
        {
            return error;
        }
    }
}

/// @brief One task owns the device, LVGL, game and PSRAM background.
void app_main(void)
{
    kct_timer *timer = NULL;
    lv_timer_t *animation = NULL;
    bool session_attempted = false;
    esp_err_t result = kct_guition_satellite_blaster_validate_profile();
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
    {
        result = kct_timer_create(&timer, KCT_TIMER_ESP);
    }
    if(result == ESP_OK)
    {
        // 480 RGB565 pixels per row are also a multiple of 64 bytes.
        background_pixels = heap_caps_aligned_alloc(64u, 2u * KCT_SATELLITE_PIXELS * sizeof(uint16_t),
            MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if(background_pixels == NULL)
        {
            result = ESP_ERR_NO_MEM;
        }
    }
    if(result == ESP_OK)
    {
        last_frame = kct_timer_now();
        (void)kct_satellite_audio_start();
        lv_indev_set_read_cb(graphics.lvgl_input, kct_guition_satellite_blaster_read_touch);
        result = kct_guition_satellite_blaster_create_screen();
    }
    if(result == ESP_OK)
    {
        animation = lv_timer_create(kct_guition_satellite_blaster_animate, 33u, NULL);
        if(animation == NULL)
        {
            result = ESP_ERR_NO_MEM;
        }
    }
    if(result == ESP_OK)
    {
        puts("Satellite Blaster: press LAUNCH, then rotate, thrust and fire.");
        result = kct_guition_satellite_blaster_run(timer);
    }

    fprintf(stderr, "Satellite Blaster stopped: %s\n", esp_err_to_name(result));
    kct_satellite_audio_stop();
    if(animation != NULL)
    {
        lv_timer_delete(animation);
    }
    if(timer != NULL)
    {
        const esp_err_t cleanup = kct_timer_delete(&timer);
        if(cleanup != ESP_OK)
        {
            fprintf(stderr, "Timer cleanup failed: %s\n", esp_err_to_name(cleanup));
        }
    }
    if(graphics.initialized)
    {
        const esp_err_t cleanup = kct_lvgl_system_deinitialize(&graphics);
        if(cleanup != ESP_OK)
        {
            fprintf(stderr, "LVGL cleanup failed: %s\n", esp_err_to_name(cleanup));
            return;
        }
    }
    heap_caps_free(background_pixels);
    background_pixels = NULL;
    if(session_attempted)
    {
        const esp_err_t cleanup = kct_device_session_deinitialize(&session);
        if(cleanup != ESP_OK)
        {
            fprintf(stderr, "Device session cleanup failed: %s\n", esp_err_to_name(cleanup));
        }
    }
}

// End of file.
