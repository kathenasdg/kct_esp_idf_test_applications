///
/// @file kct_guition_escapism_test.c
///
/// @brief Escapism LVGL arcade interface for the Guition JC4827W543C.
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

#include "kct_guition_escapism_art.h"
#include "kct_guition_escapism_game.h"

enum
{
    KCT_ESCAPISM_SCREEN_WIDTH = 480,
    KCT_ESCAPISM_SCREEN_HEIGHT = 272,
    KCT_ESCAPISM_FIELD_X = (KCT_ESCAPISM_SCREEN_WIDTH - KCT_ESCAPISM_WIDTH) / 2,
    KCT_ESCAPISM_FIELD_Y = 31,
    KCT_ESCAPISM_STEER_X = 6,
    KCT_ESCAPISM_STEER_Y = 227,
    KCT_ESCAPISM_STEER_WIDTH = 468,
    KCT_ESCAPISM_STEER_HEIGHT = 41,
    KCT_ESCAPISM_TRAIL_COUNT = 5,
    KCT_ESCAPISM_SPARK_COUNT = 24
};

_Static_assert(KCT_ESCAPISM_FIELD_Y + KCT_ESCAPISM_HEIGHT <= KCT_ESCAPISM_STEER_Y,
    "Playfield and steering control must not overlap.");
_Static_assert(KCT_ESCAPISM_STEER_Y + KCT_ESCAPISM_STEER_HEIGHT <= KCT_ESCAPISM_SCREEN_HEIGHT,
    "Steering control must fit on the display.");

typedef struct
{
    lv_obj_t *object;
    float x;
    float y;
    float velocity_x;
    float velocity_y;
    uint32_t remaining;
} kct_guition_escapism_spark;

static kct_device_session session = {0};
static kct_lvgl_system graphics = {0};
static kct_guition_escapism_game game = {0};
static lv_point_t touch_point = {0};
static bool touch_pressed;
static bool suppress_contact;

static uint16_t *background_pixels;
static lv_obj_t *canvas;
static lv_obj_t *field;
static lv_obj_t *bricks[KCT_ESCAPISM_ROWS][KCT_ESCAPISM_COLUMNS];
static uint8_t displayed_bricks[KCT_ESCAPISM_ROWS][KCT_ESCAPISM_COLUMNS];
static unsigned int displayed_sector;
static lv_obj_t *paddle;
static lv_obj_t *ball;
static lv_obj_t *halo;
static lv_obj_t *trail[KCT_ESCAPISM_TRAIL_COUNT];
static lv_point_t trail_points[KCT_ESCAPISM_TRAIL_COUNT];
static lv_point_t last_ball;
static unsigned int trail_length;
static kct_guition_escapism_spark sparks[KCT_ESCAPISM_SPARK_COUNT];
static unsigned int spark_index;
static lv_obj_t *steering_thumb;
static lv_obj_t *score_label;
static lv_obj_t *best_label;
static lv_obj_t *sector_label;
static lv_obj_t *lives_label;
static lv_obj_t *name_label;
static lv_obj_t *chain_label;
static lv_obj_t *remaining_label;
static lv_obj_t *mode_label;
static lv_obj_t *overlay;
static lv_obj_t *overlay_title;
static lv_obj_t *overlay_hint;
static uint64_t last_frame;

static const uint32_t ink = 0xf5f7ffu;
static const uint32_t muted = 0x9eafd0u;
static const uint32_t aqua = 0x8df5e6u;
static const uint32_t gold = 0xffce76u;
static const uint32_t rose = 0xff88bbu;

/// @brief Validate the compiled profiles before touching the display GPIOs.
static esp_err_t kct_guition_escapism_validate_profile(void)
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
        panel.panel_width_pixels != KCT_ESCAPISM_SCREEN_WIDTH ||
        panel.panel_height_pixels != KCT_ESCAPISM_SCREEN_HEIGHT ||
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
        touch.i2c_address == 0x5du && touch.screen_width_pixels == KCT_ESCAPISM_SCREEN_WIDTH &&
        touch.screen_height_pixels == KCT_ESCAPISM_SCREEN_HEIGHT ? ESP_OK : ESP_ERR_INVALID_STATE;
}

/// @brief Preserve valid reports, and suppress interrupted contacts after I2C errors.
static void kct_guition_escapism_read_touch(lv_indev_t *input, lv_indev_data_t *data)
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
            fprintf(stderr, "Escapism: GT911 read failed: %s; retrying.\n", esp_err_to_name(error));
        }
        suppress_contact = true;
        touch_pressed = false;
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

    data->point = touch_point;
    data->state = touch_pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

static void kct_guition_escapism_gradient(lv_obj_t *object, uint32_t top, uint32_t bottom)
{
    lv_obj_set_style_bg_opa(object, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(object, lv_color_hex(top), 0);
    lv_obj_set_style_bg_grad_color(object, lv_color_hex(bottom), 0);
    lv_obj_set_style_bg_grad_dir(object, LV_GRAD_DIR_VER, 0);
}

static lv_obj_t *kct_guition_escapism_panel(lv_obj_t *parent, int x, int y, int width, int height,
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
    kct_guition_escapism_gradient(object, top, bottom);
    lv_obj_set_style_radius(object, radius, 0);
    lv_obj_set_style_border_width(object, border != 0u ? 1 : 0, 0);
    lv_obj_set_style_border_color(object, lv_color_hex(border), 0);
    if(clickable)
    {
        lv_obj_set_style_bg_color(object, lv_color_hex(0x4e466du), LV_STATE_PRESSED);
        lv_obj_set_style_bg_grad_color(object, lv_color_hex(0x25334du), LV_STATE_PRESSED);
        lv_obj_set_style_border_color(object, lv_color_hex(aqua), LV_STATE_PRESSED);
    }
    return object;
}

static lv_obj_t *kct_guition_escapism_label(lv_obj_t *parent, int x, int y, const char *text,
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

static void kct_guition_escapism_text(lv_obj_t *label, const char *value)
{
    if(strcmp(lv_label_get_text(label), value) != 0)
    {
        lv_label_set_text(label, value);
    }
}

static void kct_guition_escapism_number(lv_obj_t *label, unsigned long number)
{
    char text[16];
    snprintf(text, sizeof(text), "%lu", number);
    kct_guition_escapism_text(label, text);
}

static void kct_guition_escapism_visible(lv_obj_t *object, bool show)
{
    if(lv_obj_is_hidden(object) == show)
    {
        lv_obj_set_hidden(object, !show);
    }
}

/// @brief Draw each brick as a small rounded jewel; armour has a bright rim.
static void kct_guition_escapism_brick_style(lv_obj_t *object, uint32_t colour, unsigned int health)
{
    const uint32_t top = kct_guition_escapism_mix(colour, 0xffffffu, health == 1u ? 105u : 150u);
    const uint32_t bottom = kct_guition_escapism_mix(colour, 0x211b37u, health == 1u ? 75u : 130u);
    const uint32_t rim = health == 3u ? 0xffffffu : health == 2u ?
        0xffdf9cu : kct_guition_escapism_mix(colour, 0xffffffu, 120u);
    kct_guition_escapism_gradient(object, top, bottom);
    lv_obj_set_style_border_color(object, lv_color_hex(rim), 0);
    lv_obj_set_style_border_width(object, health >= 2u ? 2 : 1, 0);
}

static void kct_guition_escapism_hide_effects(void)
{
    trail_length = 0u;
    for(unsigned int index = 0u; index < KCT_ESCAPISM_TRAIL_COUNT; ++index)
    {
        kct_guition_escapism_visible(trail[index], false);
    }
    for(unsigned int index = 0u; index < KCT_ESCAPISM_SPARK_COUNT; ++index)
    {
        sparks[index].remaining = 0u;
        kct_guition_escapism_visible(sparks[index].object, false);
    }
}

static void kct_guition_escapism_burst(unsigned int row, unsigned int column, bool destroyed)
{
    static const int8_t directions[][2] =
    {
        {-58, -27}, {50, -35}, {-28, 44}, {40, 37}, {0, -63}, {0, 56}
    };
    const kct_guition_escapism_rectangle brick = kct_guition_escapism_brick_rectangle(row, column);
    const uint32_t colour = kct_guition_escapism_brick_colour(game.sector, row, column);
    const unsigned int count = destroyed ? 6u : 3u;
    for(unsigned int index = 0u; index < count; ++index)
    {
        kct_guition_escapism_spark *spark = &sparks[spark_index];
        spark_index = (spark_index + 1u) % KCT_ESCAPISM_SPARK_COUNT;
        spark->x = brick.x + brick.width / 2.0f;
        spark->y = brick.y + brick.height / 2.0f;
        spark->velocity_x = directions[index][0];
        spark->velocity_y = directions[index][1];
        spark->remaining = 230000u;
        lv_obj_set_style_bg_color(spark->object,
            lv_color_hex(kct_guition_escapism_mix(colour, 0xffffffu, index % 2u == 0u ? 128u : 30u)), 0);
        lv_obj_set_style_bg_opa(spark->object, LV_OPA_COVER, 0);
        lv_obj_set_pos(spark->object, (int)spark->x, (int)spark->y);
        kct_guition_escapism_visible(spark->object, true);
    }
}

static void kct_guition_escapism_animate_sparks(uint32_t elapsed)
{
    if(game.phase == KCT_ESCAPISM_PAUSED)
    {
        return;
    }
    const float seconds = elapsed / 1000000.0f;
    for(unsigned int index = 0u; index < KCT_ESCAPISM_SPARK_COUNT; ++index)
    {
        kct_guition_escapism_spark *spark = &sparks[index];
        if(spark->remaining == 0u)
        {
            continue;
        }
        if(elapsed >= spark->remaining)
        {
            spark->remaining = 0u;
            kct_guition_escapism_visible(spark->object, false);
            continue;
        }
        spark->remaining -= elapsed;
        spark->x += spark->velocity_x * seconds;
        spark->y += spark->velocity_y * seconds;
        spark->velocity_y += 180.0f * seconds;
        lv_obj_set_pos(spark->object, (int)spark->x, (int)spark->y);
        lv_obj_set_style_bg_opa(spark->object, (lv_opa_t)(spark->remaining * 255u / 230000u), 0);
    }
}

static void kct_guition_escapism_refresh_bricks(void)
{
    const bool sector_changed = displayed_sector != game.sector;
    if(sector_changed)
    {
        displayed_sector = game.sector;
        (void)kct_guition_escapism_draw_background(background_pixels, KCT_ESCAPISM_ART_PIXELS, game.sector);
        lv_obj_invalidate(canvas);
        kct_guition_escapism_text(name_label, kct_guition_escapism_sector_name(game.sector));
        kct_guition_escapism_hide_effects();
    }
    for(unsigned int row = 0u; row < KCT_ESCAPISM_ROWS; ++row)
    {
        for(unsigned int column = 0u; column < KCT_ESCAPISM_COLUMNS; ++column)
        {
            const uint8_t health = game.bricks[row][column];
            const uint8_t previous = displayed_bricks[row][column];
            if(health == previous && !sector_changed)
            {
                continue;
            }
            if(!sector_changed && health < previous)
            {
                kct_guition_escapism_burst(row, column, health == 0u);
            }
            displayed_bricks[row][column] = health;
            lv_obj_t *object = bricks[row][column];
            kct_guition_escapism_visible(object, health != 0u);
            if(health != 0u)
            {
                kct_guition_escapism_brick_style(object,
                    kct_guition_escapism_brick_colour(game.sector, row, column), health);
            }
        }
    }
}

static void kct_guition_escapism_refresh_motion(void)
{
    const int centre_x = (int)(game.ball_x + 0.5f);
    const int centre_y = (int)(game.ball_y + 0.5f);
    const int paddle_x = (int)(game.paddle_x + 0.5f);
    const int radius = KCT_ESCAPISM_BALL_RADIUS;

    if(game.phase == KCT_ESCAPISM_PLAYING)
    {
        if(centre_x != last_ball.x || centre_y != last_ball.y)
        {
            for(unsigned int index = KCT_ESCAPISM_TRAIL_COUNT - 1u; index > 0u; --index)
            {
                trail_points[index] = trail_points[index - 1u];
            }
            trail_points[0] = last_ball;
            if(trail_length < KCT_ESCAPISM_TRAIL_COUNT)
            {
                ++trail_length;
            }
        }
        for(unsigned int index = 0u; index < KCT_ESCAPISM_TRAIL_COUNT; ++index)
        {
            const int size = 7 - (int)index;
            lv_obj_set_pos(trail[index], trail_points[index].x - size / 2, trail_points[index].y - size / 2);
            kct_guition_escapism_visible(trail[index], index < trail_length);
        }
    }
    else if(game.phase != KCT_ESCAPISM_PAUSED)
    {
        trail_length = 0u;
        for(unsigned int index = 0u; index < KCT_ESCAPISM_TRAIL_COUNT; ++index)
        {
            kct_guition_escapism_visible(trail[index], false);
        }
    }

    last_ball = (lv_point_t){centre_x, centre_y};
    lv_obj_set_pos(paddle, paddle_x - KCT_ESCAPISM_PADDLE_WIDTH / 2, KCT_ESCAPISM_PADDLE_Y);
    const bool show_ball = game.phase == KCT_ESCAPISM_PLAYING || game.phase == KCT_ESCAPISM_SERVE ||
        game.phase == KCT_ESCAPISM_PAUSED;
    kct_guition_escapism_visible(ball, show_ball);
    kct_guition_escapism_visible(halo, show_ball);
    if(show_ball)
    {
        lv_obj_set_pos(halo, centre_x - radius - 3, centre_y - radius - 3);
        lv_obj_set_pos(ball, centre_x - radius, centre_y - radius);
    }

    // The thumb reflects the actual paddle, not just the requested target.
    lv_obj_set_pos(steering_thumb, KCT_ESCAPISM_FIELD_X - KCT_ESCAPISM_STEER_X +
        paddle_x - 20, 23);
}

static void kct_guition_escapism_refresh(void)
{
    kct_guition_escapism_refresh_bricks();
    kct_guition_escapism_refresh_motion();
    kct_guition_escapism_number(score_label, (unsigned long)game.score);
    kct_guition_escapism_number(best_label, (unsigned long)game.best);
    kct_guition_escapism_number(lives_label, game.lives);

    char text[24];
    snprintf(text, sizeof(text), "%u / %u", game.sector, (unsigned int)KCT_ESCAPISM_SECTORS);
    kct_guition_escapism_text(sector_label, text);
    snprintf(text, sizeof(text), "CHAIN x%u", game.chain);
    kct_guition_escapism_text(chain_label, text);
    lv_obj_align(chain_label, LV_ALIGN_TOP_MID, 0, 4);
    snprintf(text, sizeof(text), "%u BRICKS", game.remaining);
    kct_guition_escapism_text(remaining_label, text);
    lv_obj_align(remaining_label, LV_ALIGN_TOP_RIGHT, -9, 4);

    const char *mode = "LAUNCH";
    const char *title = "READY";
    const char *hint = "DRAG BELOW, THEN LAUNCH";
    switch(game.phase)
    {
        case KCT_ESCAPISM_PLAYING:
            mode = "PAUSE";
            break;
        case KCT_ESCAPISM_PAUSED:
            mode = "RESUME";
            title = "PAUSED";
            hint = "PRESS RESUME";
            break;
        case KCT_ESCAPISM_NEXT:
            mode = "NEXT";
            title = "SECTOR CLEAR";
            hint = "PRESS NEXT";
            break;
        case KCT_ESCAPISM_GAME_OVER:
            mode = "REPLAY";
            title = "GAME OVER";
            hint = "PRESS REPLAY";
            break;
        case KCT_ESCAPISM_COMPLETE:
            mode = "REPLAY";
            title = "ESCAPED!";
            hint = "ALL FOUR SECTORS CLEARED";
            break;
        default:
            break;
    }
    kct_guition_escapism_text(mode_label, mode);
    lv_obj_center(mode_label);
    kct_guition_escapism_visible(overlay, game.phase != KCT_ESCAPISM_PLAYING);
    if(game.phase != KCT_ESCAPISM_PLAYING)
    {
        kct_guition_escapism_text(overlay_title, title);
        kct_guition_escapism_text(overlay_hint, hint);
        lv_obj_align(overlay_title, LV_ALIGN_TOP_MID, 0, 5);
        lv_obj_align(overlay_hint, LV_ALIGN_TOP_MID, 0, 30);
    }
}

static void kct_guition_escapism_mode(lv_event_t *event)
{
    (void)event;
    if(suppress_contact)
    {
        return;
    }
    const kct_guition_escapism_phase before = game.phase;
    const uint64_t now = kct_timer_now();
    kct_guition_escapism_action(&game, now);
    last_frame = now;
    if(before != KCT_ESCAPISM_PAUSED && before != KCT_ESCAPISM_PLAYING)
    {
        // On launch or replay, never draw a trail from the preceding serve.
        kct_guition_escapism_hide_effects();
        last_ball = (lv_point_t){(int)game.ball_x, (int)game.ball_y};
    }
    kct_guition_escapism_refresh();
}

static void kct_guition_escapism_steering_event(lv_event_t *event)
{
    const lv_event_code_t code = lv_event_get_code(event);
    if(suppress_contact || (code != LV_EVENT_PRESSED && code != LV_EVENT_PRESSING))
    {
        return;
    }
    lv_point_t point = {0};
    lv_indev_get_point(graphics.lvgl_input, &point);
    kct_guition_escapism_steer(&game, (float)(point.x - KCT_ESCAPISM_FIELD_X));
    if(game.phase == KCT_ESCAPISM_SERVE)
    {
        kct_guition_escapism_refresh_motion();
    }
}

static bool kct_guition_escapism_header(lv_obj_t *screen)
{
    if(kct_guition_escapism_label(screen, 8, 4, "ESCAPISM", &lv_font_montserrat_20, ink) == NULL ||
        kct_guition_escapism_label(screen, 132, 1, "SCORE", &lv_font_montserrat_12, muted) == NULL ||
        kct_guition_escapism_label(screen, 212, 1, "BEST", &lv_font_montserrat_12, muted) == NULL ||
        kct_guition_escapism_label(screen, 290, 1, "SECTOR", &lv_font_montserrat_12, muted) == NULL ||
        kct_guition_escapism_label(screen, 353, 1, "LIVES", &lv_font_montserrat_12, muted) == NULL)
    {
        return false;
    }
    score_label = kct_guition_escapism_label(screen, 132, 14, "0", &lv_font_montserrat_14, aqua);
    best_label = kct_guition_escapism_label(screen, 212, 14, "0", &lv_font_montserrat_14, ink);
    sector_label = kct_guition_escapism_label(screen, 290, 14, "1 / 4", &lv_font_montserrat_14, gold);
    lives_label = kct_guition_escapism_label(screen, 353, 14, "3", &lv_font_montserrat_14, rose);
    lv_obj_t *mode = kct_guition_escapism_panel(screen, 405, 3, 69, 26, 0x3a596du, 0x203144u,
        0x82cccfu, 6, true);
    if(score_label == NULL || best_label == NULL || sector_label == NULL || lives_label == NULL ||
        mode == NULL)
    {
        return false;
    }
    mode_label = kct_guition_escapism_label(mode, 0, 0, "LAUNCH", &lv_font_montserrat_12, ink);
    if(mode_label == NULL)
    {
        return false;
    }
    lv_obj_add_event_cb(mode, kct_guition_escapism_mode, LV_EVENT_CLICKED, NULL);
    return true;
}

static bool kct_guition_escapism_create_field(lv_obj_t *screen)
{
    field = kct_guition_escapism_panel(screen, KCT_ESCAPISM_FIELD_X, KCT_ESCAPISM_FIELD_Y,
        KCT_ESCAPISM_WIDTH, KCT_ESCAPISM_HEIGHT, 0x121a2du, 0x121a2du, 0, 0, false);
    if(field == NULL)
    {
        return false;
    }
    canvas = lv_canvas_create(field);
    if(canvas == NULL)
    {
        return false;
    }
    lv_canvas_set_buffer(canvas, background_pixels, KCT_ESCAPISM_WIDTH, KCT_ESCAPISM_HEIGHT,
        LV_COLOR_FORMAT_RGB565);
    lv_obj_set_pos(canvas, 0, 0);
    lv_obj_set_scrollable(canvas, false);
    lv_obj_set_clickable(canvas, false);

    name_label = kct_guition_escapism_label(field, 10, 4, "SUNBURST", &lv_font_montserrat_12, gold);
    chain_label = kct_guition_escapism_label(field, 0, 4, "CHAIN x0", &lv_font_montserrat_12, rose);
    remaining_label = kct_guition_escapism_label(field, 0, 4, "", &lv_font_montserrat_12, muted);
    if(name_label == NULL || chain_label == NULL || remaining_label == NULL)
    {
        return false;
    }
    for(unsigned int row = 0u; row < KCT_ESCAPISM_ROWS; ++row)
    {
        for(unsigned int column = 0u; column < KCT_ESCAPISM_COLUMNS; ++column)
        {
            const kct_guition_escapism_rectangle rect = kct_guition_escapism_brick_rectangle(row, column);
            bricks[row][column] = kct_guition_escapism_panel(field, rect.x, rect.y, rect.width, rect.height,
                0x486078u, 0x30364du, 0x6d859bu, 3, false);
            if(bricks[row][column] == NULL)
            {
                return false;
            }
        }
    }

    // Trail and glow are separate LVGL objects. Moving them invalidates
    // their old and new bounds, not the complete static background.
    for(unsigned int index = 0u; index < KCT_ESCAPISM_TRAIL_COUNT; ++index)
    {
        const int size = 7 - (int)index;
        trail[index] = kct_guition_escapism_panel(field, 0, 0, size, size,
            0xb1f8ffu, 0x8f8effu, 0, size, false);
        if(trail[index] == NULL)
        {
            return false;
        }
        lv_obj_set_style_bg_opa(trail[index], (lv_opa_t)(155u - index * 25u), 0);
        kct_guition_escapism_visible(trail[index], false);
    }
    halo = kct_guition_escapism_panel(field, 0, 0, 14, 14, 0x8df5ffu, 0x8672ffu, 0, 7, false);
    ball = kct_guition_escapism_panel(field, 0, 0, 2 * KCT_ESCAPISM_BALL_RADIUS,
        2 * KCT_ESCAPISM_BALL_RADIUS, 0xffffffu, 0x63e7ffu, 0xc3fafdu, 6, false);
    paddle = kct_guition_escapism_panel(field, 0, KCT_ESCAPISM_PADDLE_Y,
        KCT_ESCAPISM_PADDLE_WIDTH, KCT_ESCAPISM_PADDLE_HEIGHT, 0xa5fff1u, 0x658adc,
        0xc1ffefu, 4, false);
    if(halo == NULL || ball == NULL || paddle == NULL)
    {
        return false;
    }
    lv_obj_set_style_bg_opa(halo, (lv_opa_t)55u, 0);
    if(kct_guition_escapism_panel(paddle, 8, 1, KCT_ESCAPISM_PADDLE_WIDTH - 18,
        1, 0xffffffu, 0xffffffu, 0, 1, false) == NULL)
    {
        return false;
    }

    for(unsigned int index = 0u; index < KCT_ESCAPISM_SPARK_COUNT; ++index)
    {
        lv_obj_t *object = kct_guition_escapism_panel(field, 0, 0, 3, 3,
            0xffffffu, 0xffffffu, 0, 1, false);
        if(object == NULL)
        {
            return false;
        }
        sparks[index].object = object;
        kct_guition_escapism_visible(object, false);
    }

    overlay = kct_guition_escapism_panel(field, 117, 113, 214, 51, 0x293a58u, 0x1a2038u,
        0x768eaeu, 8, false);
    if(overlay == NULL)
    {
        return false;
    }
    overlay_title = kct_guition_escapism_label(overlay, 0, 0, "READY", &lv_font_montserrat_20, ink);
    overlay_hint = kct_guition_escapism_label(overlay, 0, 0, "DRAG BELOW, THEN LAUNCH",
        &lv_font_montserrat_12, aqua);
    return overlay_title != NULL && overlay_hint != NULL;
}

static bool kct_guition_escapism_create_steer(lv_obj_t *screen)
{
    lv_obj_t *pad = kct_guition_escapism_panel(screen, KCT_ESCAPISM_STEER_X, KCT_ESCAPISM_STEER_Y,
        KCT_ESCAPISM_STEER_WIDTH, KCT_ESCAPISM_STEER_HEIGHT, 0x28374fu, 0x151a31u,
        0x516783u, 8, true);
    if(pad == NULL)
    {
        return false;
    }
    lv_obj_t *caption = kct_guition_escapism_label(pad, 0, 0, "DRAG TO STEER",
        &lv_font_montserrat_12, ink);
    if(caption == NULL)
    {
        return false;
    }
    lv_obj_align(caption, LV_ALIGN_TOP_MID, 0, 3);
    if(kct_guition_escapism_label(pad, 12, 3, LV_SYMBOL_LEFT, &lv_font_montserrat_12, aqua) == NULL ||
        kct_guition_escapism_label(pad, 443, 3, LV_SYMBOL_RIGHT, &lv_font_montserrat_12, aqua) == NULL ||
        kct_guition_escapism_panel(pad, 10, 27, 448, 3, 0x516b91u, 0x30405cu, 0, 2, false) == NULL)
    {
        return false;
    }
    steering_thumb = kct_guition_escapism_panel(pad, 0, 23, 40, 11, 0x96ffecu, 0x5fb7d7u,
        0xc4fff8u, 6, false);
    if(steering_thumb == NULL)
    {
        return false;
    }
    lv_obj_add_event_cb(pad, kct_guition_escapism_steering_event, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(pad, kct_guition_escapism_steering_event, LV_EVENT_PRESSING, NULL);
    return true;
}

static esp_err_t kct_guition_escapism_create_screen(void)
{
    lv_obj_t *screen = lv_screen_active();
    if(screen == NULL)
    {
        return ESP_ERR_INVALID_STATE;
    }
    lv_obj_remove_style_all(screen);
    lv_obj_set_scrollable(screen, false);
    lv_obj_set_style_pad_all(screen, 0, 0);
    kct_guition_escapism_gradient(screen, 0x24223bu, 0x0c1225u);
    if(!kct_guition_escapism_header(screen) || !kct_guition_escapism_create_field(screen) ||
        !kct_guition_escapism_create_steer(screen))
    {
        return ESP_ERR_NO_MEM;
    }

    kct_guition_escapism_refresh();
    return ESP_OK;
}

static void kct_guition_escapism_animate(lv_timer_t *timer)
{
    (void)timer;
    const uint64_t now = kct_timer_now();
    const uint64_t measured = now >= last_frame ? now - last_frame : 0u;
    last_frame = now;
    const uint32_t elapsed = measured > 50000u ? 50000u : (uint32_t)measured;
    if(kct_guition_escapism_advance(&game, now))
    {
        kct_guition_escapism_refresh();
    }
    kct_guition_escapism_animate_sparks(elapsed);
}

static esp_err_t kct_guition_escapism_run(kct_timer *timer)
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
    esp_err_t result = kct_guition_escapism_validate_profile();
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
        // 448 RGB565 pixels per row are also a multiple of 64 bytes.
        background_pixels = heap_caps_aligned_alloc(64u, KCT_ESCAPISM_ART_PIXELS * sizeof(uint16_t),
            MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if(background_pixels == NULL)
        {
            result = ESP_ERR_NO_MEM;
        }
    }
    if(result == ESP_OK)
    {
        last_frame = kct_timer_now();
        kct_guition_escapism_initialize(&game, last_frame);
        lv_indev_set_read_cb(graphics.lvgl_input, kct_guition_escapism_read_touch);
        result = kct_guition_escapism_create_screen();
    }
    if(result == ESP_OK)
    {
        animation = lv_timer_create(kct_guition_escapism_animate, 16u, NULL);
        if(animation == NULL)
        {
            result = ESP_ERR_NO_MEM;
        }
    }
    if(result == ESP_OK)
    {
        puts("Escapism: drag the bottom control to steer; press LAUNCH.");
        result = kct_guition_escapism_run(timer);
    }

    fprintf(stderr, "Escapism stopped: %s\n", esp_err_to_name(result));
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
