///
/// @file kct_guition_prism_test.c
///
/// @brief Prism Drop LVGL game for the Guition JC4827W543C.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <stdio.h>
#include <string.h>

#include "esp_err.h"
#include "esp_heap_caps.h"
#include "esp_random.h"

#include "kct_device_configuration.h"
#include "kct_device_session.h"
#include "kct_lvgl_system.h"
#include "kct_timers.h"

#include "kct_guition_prism_art.h"
#include "kct_guition_prism_game.h"

enum
{
    KCT_PRISM_SCREEN_WIDTH = KCT_PRISM_BACKGROUND_WIDTH,
    KCT_PRISM_SCREEN_HEIGHT = KCT_PRISM_BACKGROUND_HEIGHT,
    KCT_PRISM_CONTROL_SPACING = KCT_PRISM_SCREEN_WIDTH / KCT_PRISM_CONTROL_COUNT,
    KCT_PRISM_CONTROL_WIDTH = KCT_PRISM_CONTROL_SPACING - 6,
    KCT_PRISM_CONTROL_Y = 225,
    KCT_PRISM_CONTROL_HEIGHT = 43
};

_Static_assert(KCT_PRISM_SCREEN_WIDTH % KCT_PRISM_CONTROL_COUNT == 0,
    "Control lanes must span the display evenly.");
_Static_assert(KCT_PRISM_CONTROL_Y + KCT_PRISM_CONTROL_HEIGHT <= KCT_PRISM_SCREEN_HEIGHT,
    "Control buttons must fit inside the screen.");

static kct_device_session session = {0};
static kct_lvgl_system graphics = {0};
static kct_guition_prism_game game = {0};
static lv_point_t touch_point = {0};
static bool touch_pressed;
static bool suppress_contact;
static uint64_t repeat_deadline;
static kct_guition_prism_control held_control = KCT_PRISM_CONTROL_COUNT;
static kct_guition_prism_control controls[KCT_PRISM_CONTROL_COUNT] =
{
    KCT_PRISM_LEFT, KCT_PRISM_ROTATE_LEFT, KCT_PRISM_DOWN,
    KCT_PRISM_DROP, KCT_PRISM_ROTATE_RIGHT, KCT_PRISM_RIGHT
};

static uint16_t *background_pixels;
static uint16_t *board_pixels;
static uint16_t *preview_pixels;
static lv_obj_t *board;
static lv_obj_t *preview;
static lv_obj_t *score_label;
static lv_obj_t *best_label;
static lv_obj_t *rows_label;
static lv_obj_t *level_label;
static lv_obj_t *chain_label;
static lv_obj_t *progress_label;
static lv_obj_t *progress_bar;
static lv_obj_t *phase_label;
static lv_obj_t *mode_label;
static lv_obj_t *overlay;
static lv_obj_t *overlay_title;
static lv_obj_t *overlay_hint;
static uint8_t displayed_next[KCT_PRISM_NEXT] = {UINT8_MAX, UINT8_MAX};

static const uint32_t ink = 0xfff7ffu;
static const uint32_t rose_muted = 0xffd0dfu;
static const uint32_t mint_muted = 0xbcefe6u;
static const uint32_t cyan = 0x91ffdfu;
static const uint32_t lavender = 0xf0c2ffu;
static const uint32_t amber = 0xffdf9du;

/// @brief Reject a different board or unsupported display geometry.
static esp_err_t kct_guition_prism_validate_profile(void)
{
    const char *expected = "guition_jc4827w543c";
    const kct_device_configuration_identity display = kct_device_configuration_get_display_identity();
    const kct_device_configuration_identity mcu = kct_device_configuration_get_mcu_board_identity();
    if(display.device_id == NULL || mcu.device_id == NULL ||
        strcmp(display.device_id, expected) != 0 || strcmp(mcu.device_id, expected) != 0)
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
        panel.bus != KCT_DISPLAY_WITH_MCU_DEVICES_BUS_QSPI ||
        panel.panel_width_pixels != KCT_PRISM_SCREEN_WIDTH ||
        panel.panel_height_pixels != KCT_PRISM_SCREEN_HEIGHT ||
        panel.rotation != KCT_DISPLAY_WITH_MCU_DEVICES_ROTATION_ZERO)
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
    return touch.controller == KCT_TOUCH_CONTROLLERS_CONTROLLER_GT911 &&
        touch.i2c_address == 0x5du && touch.screen_width_pixels == KCT_PRISM_SCREEN_WIDTH &&
        touch.screen_height_pixels == KCT_PRISM_SCREEN_HEIGHT ? ESP_OK : ESP_ERR_INVALID_STATE;
}

/// @brief A read fault cancels a held gesture without firing a click on recovery.
static void kct_guition_prism_read_touch(lv_indev_t *input, lv_indev_data_t *data)
{
    (void)input;
    kct_touch_controllers_point point = {0};
    size_t count = 0u;
    bool fresh = false;
    const esp_err_t error = kct_touch_controllers_gt911_read_fresh_points(
        &session.touch_display.touch_device, &point, 1u, &count, &fresh, 20);
    if(error != ESP_OK)
    {
        if(!suppress_contact)
        {
            fprintf(stderr, "Prism Drop: GT911 read failed: %s; retrying.\n", esp_err_to_name(error));
        }
        touch_pressed = false;
        suppress_contact = true;
        held_control = KCT_PRISM_CONTROL_COUNT;
    }
    else if(fresh)
    {
        const bool pressed = count != 0u && point.is_pressed;
        if(!pressed)
        {
            suppress_contact = false;
        }
        touch_pressed = pressed && !suppress_contact;
        if(touch_pressed)
        {
            touch_point.x = point.x_position;
            touch_point.y = point.y_position;
        }
    }
    // A missed report is not a finger release. A failed read must not become
    // a sticky LVGL display error.
    data->point = touch_point;
    data->state = touch_pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

static void kct_guition_prism_gradient(lv_obj_t *object, uint32_t top, uint32_t bottom)
{
    lv_obj_set_style_bg_opa(object, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(object, lv_color_hex(top), 0);
    lv_obj_set_style_bg_grad_color(object, lv_color_hex(bottom), 0);
    lv_obj_set_style_bg_grad_dir(object, LV_GRAD_DIR_VER, 0);
}

/// @brief All panels use explicit screen-relative geometry and no scrolling.
static lv_obj_t *kct_guition_prism_panel(lv_obj_t *parent, int x, int y, int width, int height,
    uint32_t top, uint32_t bottom, uint32_t border, int radius, bool clickable)
{
    lv_obj_t *object = clickable ? lv_button_create(parent) : lv_obj_create(parent);
    if(object == NULL)
    {
        return NULL;
    }
    lv_obj_remove_style_all(object);
    lv_obj_set_pos(object, x, y);
    lv_obj_set_size(object, width, height);
    lv_obj_set_scrollable(object, false);
    lv_obj_set_clickable(object, clickable);
    lv_obj_set_style_pad_all(object, 0, 0);
    kct_guition_prism_gradient(object, top, bottom);
    lv_obj_set_style_radius(object, radius, 0);
    lv_obj_set_style_border_width(object, border != 0u ? 1 : 0, 0);
    lv_obj_set_style_border_color(object, lv_color_hex(border), 0);
    if(clickable)
    {
        // Retain the button's own hue when pressed rather than using a common grey.
        lv_obj_set_style_bg_color(object, lv_color_hex(kct_guition_prism_mix(top, 0xffffffu, 55u)),
            LV_STATE_PRESSED);
        lv_obj_set_style_bg_grad_color(object, lv_color_hex(kct_guition_prism_mix(bottom, 0xffffffu, 35u)),
            LV_STATE_PRESSED);
        lv_obj_set_style_border_color(object, lv_color_hex(kct_guition_prism_mix(border, 0xffffffu, 100u)),
            LV_STATE_PRESSED);
    }
    return object;
}

static lv_obj_t *kct_guition_prism_label(lv_obj_t *parent, int x, int y, const char *text,
    const lv_font_t *font, uint32_t colour)
{
    lv_obj_t *label = lv_label_create(parent);
    if(label == NULL)
    {
        return NULL;
    }
    lv_obj_set_pos(label, x, y);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(colour), 0);
    lv_obj_set_clickable(label, false);
    lv_label_set_text(label, text);
    return label;
}

static void kct_guition_prism_text(lv_obj_t *label, const char *value)
{
    if(strcmp(lv_label_get_text(label), value) != 0)
    {
        lv_label_set_text(label, value);
    }
}

static void kct_guition_prism_number(lv_obj_t *label, uint32_t number)
{
    char text[16];
    snprintf(text, sizeof(text), "%lu", (unsigned long)number);
    kct_guition_prism_text(label, text);
}

static void kct_guition_prism_center_label(lv_obj_t *label, int y)
{
    lv_obj_align(label, LV_ALIGN_TOP_MID, 0, y);
}

static lv_obj_t *kct_guition_prism_canvas(lv_obj_t *parent, int x, int y, int width, int height,
    uint16_t *pixels)
{
    lv_obj_t *canvas = lv_canvas_create(parent);
    if(canvas != NULL)
    {
        lv_canvas_set_buffer(canvas, pixels, width, height, LV_COLOR_FORMAT_RGB565);
        lv_obj_set_pos(canvas, x, y);
        lv_obj_set_clickable(canvas, false);
        lv_obj_set_scrollable(canvas, false);
    }
    return canvas;
}

/// @brief Repaint only on a game or animation change. Preview updates on queue changes.
static void kct_guition_prism_refresh(void)
{
    if(kct_guition_prism_draw_board(board_pixels, KCT_PRISM_ART_PIXELS, &game))
    {
        lv_obj_invalidate(board);
    }

    if(memcmp(displayed_next, game.next, sizeof(displayed_next)) != 0)
    {
        if(kct_guition_prism_draw_preview(preview_pixels, KCT_PRISM_PREVIEW_PIXELS, &game))
        {
            memcpy(displayed_next, game.next, sizeof(displayed_next));
            lv_obj_invalidate(preview);
        }
    }
    kct_guition_prism_number(score_label, game.score);
    kct_guition_prism_number(best_label, game.best);
    kct_guition_prism_number(rows_label, game.rows);
    kct_guition_prism_number(level_label, kct_guition_prism_level(&game));
    char text[24];
    snprintf(text, sizeof(text), "x%lu", (unsigned long)game.combo);
    kct_guition_prism_text(chain_label, text);
    const unsigned int level = kct_guition_prism_level(&game);
    const unsigned int progress = level == KCT_PRISM_MAX_LEVEL ? KCT_PRISM_ROWS_PER_LEVEL :
        game.rows % KCT_PRISM_ROWS_PER_LEVEL;
    if(lv_bar_get_value(progress_bar) != (int32_t)progress)
    {
        lv_bar_set_value(progress_bar, (int32_t)progress, LV_ANIM_OFF);
    }
    if(level == KCT_PRISM_MAX_LEVEL)
    {
        kct_guition_prism_text(progress_label, "MAX SPEED");
    }
    else
    {
        snprintf(text, sizeof(text), "%u / %u ROWS", progress, (unsigned int)KCT_PRISM_ROWS_PER_LEVEL);
        kct_guition_prism_text(progress_label, text);
    }

    const char *phase = "READY";
    const char *mode = "PLAY";
    const char *title = "READY";
    const char *hint = "PRESS PLAY";
    if(game.phase == KCT_PRISM_RUNNING)
    {
        phase = game.clear_mask != 0u ? "ROW CLEAR" : "IN PLAY";
        mode = "PAUSE";
    }
    else if(game.phase == KCT_PRISM_PAUSED)
    {
        phase = "PAUSED";
        mode = "RESUME";
        title = "PAUSED";
        hint = "PRESS RESUME";
    }
    else if(game.phase == KCT_PRISM_OVER)
    {
        phase = "GAME OVER";
        mode = "REPLAY";
        title = "WELL FULL";
        hint = "PRESS REPLAY";
    }
    kct_guition_prism_text(phase_label, phase);
    kct_guition_prism_center_label(phase_label, 5);
    kct_guition_prism_text(mode_label, mode);
    lv_obj_center(mode_label);
    if(game.phase != KCT_PRISM_RUNNING)
    {
        kct_guition_prism_text(overlay_title, title);
        kct_guition_prism_text(overlay_hint, hint);
        kct_guition_prism_center_label(overlay_title, 13);
        kct_guition_prism_center_label(overlay_hint, 43);
        held_control = KCT_PRISM_CONTROL_COUNT;
    }
    if(lv_obj_is_hidden(overlay) == (game.phase != KCT_PRISM_RUNNING))
    {
        lv_obj_set_hidden(overlay, game.phase == KCT_PRISM_RUNNING);
    }
}

static void kct_guition_prism_mode(lv_event_t *event)
{
    (void)event;
    if(!suppress_contact)
    {
        held_control = KCT_PRISM_CONTROL_COUNT;
        kct_guition_prism_toggle(&game, kct_timer_now());
        kct_guition_prism_refresh();
    }
}

static bool kct_guition_prism_repeats(kct_guition_prism_control control)
{
    return control == KCT_PRISM_LEFT || control == KCT_PRISM_RIGHT || control == KCT_PRISM_DOWN;
}

/// @brief Move/down repeat when held; rotate and hard drop fire once per tap.
static void kct_guition_prism_control_event(lv_event_t *event)
{
    const kct_guition_prism_control control = *(const kct_guition_prism_control *)lv_event_get_user_data(event);
    const lv_event_code_t code = lv_event_get_code(event);
    if(code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST)
    {
        if(held_control == control)
        {
            held_control = KCT_PRISM_CONTROL_COUNT;
        }
        return;
    }
    if(suppress_contact || game.phase != KCT_PRISM_RUNNING)
    {
        return;
    }
    if(code == LV_EVENT_PRESSED && kct_guition_prism_repeats(control))
    {
        held_control = control;
        repeat_deadline = kct_timer_now() + 220000u;
        if(kct_guition_prism_action(&game, control))
        {
            kct_guition_prism_refresh();
        }
    }
    else if(code == LV_EVENT_CLICKED && !kct_guition_prism_repeats(control))
    {
        if(kct_guition_prism_action(&game, control))
        {
            kct_guition_prism_refresh();
        }
    }
}

/// @brief Original arrow glyphs; data is static because LVGL borrows the points.
static lv_obj_t *kct_guition_prism_arrow(lv_obj_t *parent, unsigned int index, uint32_t colour)
{
    static const lv_point_precise_t points[KCT_PRISM_CONTROL_COUNT][11] =
    {
        {{23, 10}, {4, 10}, {12, 2}, {4, 10}, {12, 18}},
        {{5, 9}, {5, 16}, {11, 20}, {18, 19}, {23, 14}, {23, 8}, {18, 3},
            {9, 3}, {15, 0}, {9, 3}, {15, 8}},
        {{13, 1}, {13, 19}, {5, 11}, {13, 19}, {21, 11}},
        {{5, 2}, {13, 10}, {21, 2}, {13, 10}, {13, 19}, {5, 11},
            {13, 19}, {21, 11}},
        {{21, 9}, {21, 16}, {15, 20}, {8, 19}, {3, 14}, {3, 8}, {8, 3},
            {17, 3}, {11, 0}, {17, 3}, {11, 8}},
        {{3, 10}, {22, 10}, {14, 2}, {22, 10}, {14, 18}}
    };
    static const uint8_t lengths[KCT_PRISM_CONTROL_COUNT] = {5, 11, 5, 8, 11, 5};
    lv_obj_t *line = lv_line_create(parent);
    if(line != NULL)
    {
        lv_obj_remove_style_all(line);
        lv_obj_set_pos(line, (KCT_PRISM_CONTROL_WIDTH - 26) / 2, 2);
        lv_obj_set_size(line, 26, 23);
        lv_obj_set_style_line_width(line, 2, 0);
        lv_obj_set_style_line_color(line, lv_color_hex(colour), 0);
        lv_obj_set_style_line_opa(line, LV_OPA_COVER, 0);
        lv_obj_set_style_line_rounded(line, true, 0);
        lv_obj_set_clickable(line, false);
        lv_line_set_points(line, points[index], lengths[index]);
    }
    return line;
}

static bool kct_guition_prism_scorecard(lv_obj_t *screen)
{
    lv_obj_t *card = kct_guition_prism_panel(screen, 6, 30, 147, 188, 0x78395du, 0x381c48u,
        0xf3a7b9u, 8, false);
    if(card == NULL)
    {
        return false;
    }
    if(kct_guition_prism_label(card, 10, 8, "SCORE", &lv_font_montserrat_12, rose_muted) == NULL ||
        kct_guition_prism_label(card, 10, 57, "SESSION BEST", &lv_font_montserrat_12, rose_muted) == NULL)
    {
        return false;
    }
    score_label = kct_guition_prism_label(card, 10, 23, "0", &lv_font_montserrat_28, amber);
    best_label = kct_guition_prism_label(card, 10, 73, "0", &lv_font_montserrat_14, 0xffb99du);
    if(kct_guition_prism_panel(card, 10, 97, 125, 1, 0xb27094u, 0xb27094u, 0, 0, false) == NULL ||
        kct_guition_prism_label(card, 10, 104, "ROWS", &lv_font_montserrat_12, rose_muted) == NULL ||
        kct_guition_prism_label(card, 93, 104, "LEVEL", &lv_font_montserrat_12, rose_muted) == NULL)
    {
        return false;
    }
    rows_label = kct_guition_prism_label(card, 10, 120, "0", &lv_font_montserrat_20, ink);
    level_label = kct_guition_prism_label(card, 93, 120, "1", &lv_font_montserrat_20, amber);
    progress_label = kct_guition_prism_label(card, 10, 151, "0 / 6 ROWS", &lv_font_montserrat_12, rose_muted);
    progress_bar = lv_bar_create(card);
    if(score_label == NULL || best_label == NULL || rows_label == NULL || level_label == NULL ||
        progress_label == NULL || progress_bar == NULL)
    {
        return false;
    }
    lv_obj_remove_style_all(progress_bar);
    lv_obj_set_pos(progress_bar, 10, 168);
    lv_obj_set_size(progress_bar, 125, 7);
    lv_obj_set_style_bg_color(progress_bar, lv_color_hex(0x35193fu), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(progress_bar, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(progress_bar, 3, LV_PART_MAIN);
    lv_obj_set_style_bg_color(progress_bar, lv_color_hex(0xffc076u), LV_PART_INDICATOR);
    lv_obj_set_style_bg_grad_color(progress_bar, lv_color_hex(0xf48aaeu), LV_PART_INDICATOR);
    lv_obj_set_style_bg_grad_dir(progress_bar, LV_GRAD_DIR_HOR, LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(progress_bar, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_radius(progress_bar, 3, LV_PART_INDICATOR);
    lv_bar_set_range(progress_bar, 0, KCT_PRISM_ROWS_PER_LEVEL);
    lv_obj_set_clickable(progress_bar, false);
    return true;
}

static bool kct_guition_prism_nextcard(lv_obj_t *screen)
{
    lv_obj_t *card = kct_guition_prism_panel(screen, 327, 30, 147, 188, 0x286d69u, 0x18374du,
        0x83e5cdu, 8, false);
    if(card == NULL)
    {
        return false;
    }
    if(kct_guition_prism_label(card, 12, 8, "NEXT", &lv_font_montserrat_12, cyan) == NULL ||
        kct_guition_prism_label(card, 82, 8, "THEN", &lv_font_montserrat_12, amber) == NULL)
    {
        return false;
    }
    preview = kct_guition_prism_canvas(card, 9, 27, KCT_PRISM_PREVIEW_WIDTH, KCT_PRISM_PREVIEW_HEIGHT,
        preview_pixels);
    if(preview == NULL ||
        kct_guition_prism_panel(card, 10, 101, 125, 1, 0x609e9du, 0x609e9du, 0, 0, false) == NULL ||
        kct_guition_prism_label(card, 10, 108, "ROW CHAIN", &lv_font_montserrat_12, mint_muted) == NULL)
    {
        return false;
    }
    chain_label = kct_guition_prism_label(card, 10, 124, "x0", &lv_font_montserrat_28, lavender);
    if(chain_label == NULL)
    {
        return false;
    }
    return kct_guition_prism_label(card, 10, 164, "Outline = landing", &lv_font_montserrat_12, mint_muted) != NULL;
}

static esp_err_t kct_guition_prism_create_screen(void)
{
    lv_obj_t *screen = lv_screen_active();
    if(screen == NULL)
    {
        return ESP_ERR_INVALID_STATE;
    }
    lv_obj_remove_style_all(screen);
    lv_obj_set_scrollable(screen, false);
    lv_obj_set_style_pad_all(screen, 0, 0);
    kct_guition_prism_gradient(screen, 0x563773u, 0x252c5cu);

    // The backdrop is a single static canvas. LVGL composites the other
    // objects above it without regenerating the full-screen raster per frame.
    if(!kct_guition_prism_draw_background(background_pixels, KCT_PRISM_BACKGROUND_PIXELS) ||
        kct_guition_prism_canvas(screen, 0, 0, KCT_PRISM_BACKGROUND_WIDTH,
            KCT_PRISM_BACKGROUND_HEIGHT, background_pixels) == NULL)
    {
        return ESP_ERR_NO_MEM;
    }

    if(kct_guition_prism_label(screen, 9, 2, "PRISM DROP", &lv_font_montserrat_20, ink) == NULL)
    {
        return ESP_ERR_NO_MEM;
    }

    // Compact status capsule; title and action are kept out of the playfield.
    lv_obj_t *status = kct_guition_prism_panel(screen, 171, 3, 138, 24, 0x674080u, 0x3b295cu,
        0xd3a4efu, 8, false);
    lv_obj_t *mode = kct_guition_prism_panel(screen, 392, 2, 82, 25, 0x387f69u, 0x245f58u,
        0x94efcau, 7, true);
    if(status == NULL || mode == NULL)
    {
        return ESP_ERR_NO_MEM;
    }
    phase_label = kct_guition_prism_label(status, 0, 0, "READY", &lv_font_montserrat_12, lavender);
    mode_label = kct_guition_prism_label(mode, 0, 0, "PLAY", &lv_font_montserrat_12, ink);
    if(phase_label == NULL || mode_label == NULL)
    {
        return ESP_ERR_NO_MEM;
    }
    lv_obj_add_event_cb(mode, kct_guition_prism_mode, LV_EVENT_CLICKED, NULL);

    board = kct_guition_prism_canvas(screen, 160, 28, KCT_PRISM_ART_WIDTH, KCT_PRISM_ART_HEIGHT, board_pixels);
    if(board == NULL || !kct_guition_prism_scorecard(screen) || !kct_guition_prism_nextcard(screen))
    {
        return ESP_ERR_NO_MEM;
    }

    overlay = kct_guition_prism_panel(screen, 164, 85, 152, 70, 0x714575u, 0x302b58u,
        0xffbddeu, 8, false);
    if(overlay == NULL)
    {
        return ESP_ERR_NO_MEM;
    }
    overlay_title = kct_guition_prism_label(overlay, 0, 0, "READY", &lv_font_montserrat_20, ink);
    overlay_hint = kct_guition_prism_label(overlay, 0, 0, "PRESS PLAY", &lv_font_montserrat_12, amber);
    if(overlay_title == NULL || overlay_hint == NULL)
    {
        return ESP_ERR_NO_MEM;
    }

    // Six exact 80-pixel lanes span the entire 480-pixel bottom edge.
    static const char *const captions[KCT_PRISM_CONTROL_COUNT] =
        {"LEFT", "TURN L", "DOWN", "DROP", "TURN R", "RIGHT"};
    // Sapphire, violet, jade, amber, rose and turquoise identify each control.
    static const uint32_t colours[KCT_PRISM_CONTROL_COUNT][3] =
    {
        {0x416eaeu, 0x263c78u, 0xa8d9ffu},
        {0x7853a8u, 0x452b73u, 0xe0b9ffu},
        {0x3b8560u, 0x24523eu, 0xc6f79du},
        {0xa55d38u, 0x663527u, 0xffd59bu},
        {0x9d4b80u, 0x582c62u, 0xffbbe7u},
        {0x2c8296u, 0x235064u, 0xa2fff0u}
    };
    for(unsigned int index = 0u; index < KCT_PRISM_CONTROL_COUNT; ++index)
    {
        const uint32_t accent = colours[index][2];
        lv_obj_t *button = kct_guition_prism_panel(screen,
            3 + (int)index * KCT_PRISM_CONTROL_SPACING, KCT_PRISM_CONTROL_Y,
            KCT_PRISM_CONTROL_WIDTH, KCT_PRISM_CONTROL_HEIGHT, colours[index][0],
            colours[index][1], accent, 7, true);
        if(button == NULL || kct_guition_prism_arrow(button, index, accent) == NULL)
        {
            return ESP_ERR_NO_MEM;
        }
        lv_obj_t *caption = kct_guition_prism_label(button, 0, 0, captions[index],
            &lv_font_montserrat_12, ink);
        if(caption == NULL)
        {
            return ESP_ERR_NO_MEM;
        }
        kct_guition_prism_center_label(caption, 26);
        lv_obj_add_event_cb(button, kct_guition_prism_control_event, LV_EVENT_ALL, &controls[index]);
    }

    kct_guition_prism_refresh();
    return ESP_OK;
}

/// @brief Time-based game movement and repeat handling, independent of FPS.
static void kct_guition_prism_animate(lv_timer_t *timer)
{
    (void)timer;
    const uint64_t now = kct_timer_now();
    bool changed = kct_guition_prism_advance(&game, now);
    if(held_control != KCT_PRISM_CONTROL_COUNT && !suppress_contact && touch_pressed &&
        game.phase == KCT_PRISM_RUNNING && now >= repeat_deadline)
    {
        const kct_guition_prism_control control = held_control;
        repeat_deadline = now + (control == KCT_PRISM_DOWN ? 55000u : 85000u);
        changed = kct_guition_prism_action(&game, control) || changed;
    }
    if(changed)
    {
        kct_guition_prism_refresh();
    }
}

static esp_err_t kct_guition_prism_run(kct_timer *timer)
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

/// @brief One owner task for the device session, LVGL, game and canvases.
void app_main(void)
{
    kct_timer *timer = NULL;
    lv_timer_t *animation = NULL;
    bool session_attempted = false;
    esp_err_t result = kct_guition_prism_validate_profile();
    if(result == ESP_OK)
    {
        session_attempted = true;
        result = kct_device_session_initialize_from_build_profile(&session, false);
    }
    if(result == ESP_OK && (session.touch_display.detected_touch_controller !=
        KCT_TOUCH_CONTROLLERS_CONTROLLER_GT911 || session.touch_display.detected_touch_i2c_address != 0x5du ||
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
        // All three canvases are 64-byte aligned, and each RGB565 row
        // is a multiple of 64 bytes. LVGL borrows rather than owns them.
        background_pixels = heap_caps_aligned_alloc(64u, KCT_PRISM_BACKGROUND_PIXELS * sizeof(uint16_t),
            MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        board_pixels = heap_caps_aligned_alloc(64u, KCT_PRISM_ART_PIXELS * sizeof(uint16_t),
            MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        preview_pixels = heap_caps_aligned_alloc(64u, KCT_PRISM_PREVIEW_PIXELS * sizeof(uint16_t),
            MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if(background_pixels == NULL || board_pixels == NULL || preview_pixels == NULL)
        {
            result = ESP_ERR_NO_MEM;
        }
    }
    if(result == ESP_OK)
    {
        kct_guition_prism_initialize(&game, esp_random(), kct_timer_now());
        lv_indev_set_read_cb(graphics.lvgl_input, kct_guition_prism_read_touch);
        result = kct_guition_prism_create_screen();
    }
    if(result == ESP_OK)
    {
        animation = lv_timer_create(kct_guition_prism_animate, 25u, NULL);
        if(animation == NULL)
        {
            result = ESP_ERR_NO_MEM;
        }
    }
    if(result == ESP_OK)
    {
        puts("Prism Drop: PLAY; use the six bottom arrow controls.");
        result = kct_guition_prism_run(timer);
    }

    fprintf(stderr, "Prism Drop stopped: %s\n", esp_err_to_name(result));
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
    // Do not free borrowed canvas memory before LVGL has released its objects.
    heap_caps_free(background_pixels);
    heap_caps_free(board_pixels);
    heap_caps_free(preview_pixels);
    background_pixels = NULL;
    board_pixels = NULL;
    preview_pixels = NULL;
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
