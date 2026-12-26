///
/// @file kct_guition_witch_test.c
///
/// @brief LVGL witch pumpkin blast on the Guition JC4827W543C.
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

#include "kct_device_configuration.h"
#include "kct_device_session.h"
#include "kct_lvgl_system.h"
#include "kct_lvgl_system_fps_meter.h"
#include "kct_timers.h"
#include "kct_guition_witch_scene.h"
#include "kct_guition_witch_audio.h"

extern const lv_image_dsc_t kct_witch_stall, kct_witch_witch;
extern const lv_image_dsc_t kct_witch_pumpkin0, kct_witch_pumpkin1,
    kct_witch_pumpkin2, kct_witch_pumpkin3;
extern const lv_image_dsc_t kct_witch_explosion0, kct_witch_explosion1, kct_witch_explosion2,
    kct_witch_explosion3, kct_witch_explosion4, kct_witch_explosion5;
static const lv_image_dsc_t *const pumpkins[] = {&kct_witch_pumpkin0, &kct_witch_pumpkin1,
    &kct_witch_pumpkin2, &kct_witch_pumpkin3};
static const lv_image_dsc_t *const explosions[] = {&kct_witch_explosion0, &kct_witch_explosion1,
    &kct_witch_explosion2, &kct_witch_explosion3, &kct_witch_explosion4, &kct_witch_explosion5};
static kct_device_session session;
static kct_lvgl_system graphics;
static kct_lvgl_system_fps_meter fps_meter;
static kct_guition_witch_scene scene;
static lv_obj_t *targets[KCT_WITCH_TARGETS], *explosion, *score, *spells, *fps, *sound_label;
static lv_obj_t *charge, *charge_label, *button, *button_label, *hint, *result_panel, *result_label;
static lv_obj_t *shot_markers[KCT_WITCH_SHOTS], *charge_glow;
static lv_point_t touch_point;
static bool touch_pressed, muted;
static esp_err_t touch_error = ESP_OK;
static int displayed_explosion = -1;
static bool audio_status;

static void publish_audio(void)
{
    const witch_sound_command command =
    {
        .casts = scene.cast_events,
        .hits = scene.hit_events,
        .power = scene.power,
        .rising = kct_guition_witch_charge_rising(&scene),
        .muted = muted
    };
    witch_audio_submit(&command);
}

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
        configuration.panel_width_pixels != KCT_WITCH_WIDTH ||
        configuration.panel_height_pixels != KCT_WITCH_HEIGHT ||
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
        touch_configuration.screen_width_pixels != KCT_WITCH_WIDTH ||
        touch_configuration.screen_height_pixels != KCT_WITCH_HEIGHT)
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
    esp_err_t result = i2c_master_transmit_receive(session.touch_display.touch_i2c_device_handle,
        status_register, sizeof(status_register), &status, sizeof(status), 20);
    if(result == ESP_OK && (status & 0x80u) != 0u)
    {
        kct_touch_controllers_point points[5] = {0};
        size_t count = 0u;
        result = kct_device_session_read_touch_points(&session, points,
            sizeof(points) / sizeof(points[0]), &count);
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
    if(touch_pressed && !was_pressed && touch_point.x >= 340 && touch_point.x < 395 &&
        touch_point.y < 34)
    {
        muted = !muted;
    }
    kct_guition_witch_scene_touch(&scene, touch_pressed, (uint16_t)touch_point.x,
        (uint16_t)touch_point.y, kct_timer_now());
    publish_audio();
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

/// Each line owns its point storage for its entire LVGL lifetime.
typedef struct
{
    lv_obj_t *object;
    lv_point_precise_t points[8];
} stroke;

static stroke wand, wand_core, aim, bolt[6], sparks[8];
static int previous_x[KCT_WITCH_TARGETS], previous_explosion_x = -1;
static bool previous_destroyed[KCT_WITCH_TARGETS];
static int previous_aim_x = 1000, previous_aim_y = 1000;
static int previous_power = -1, previous_phase = -1, previous_outcome = -1;
static unsigned previous_score = 999u, previous_attempts = 999u;
static bool previous_mute;
static uint64_t previous_effect_tick = UINT64_MAX;
static int previous_end_x = -999, previous_end_y = -999;
static int previous_glow_power = -1;

static void plain(lv_obj_t *o, int x, int y, int w, int h)
{
    lv_obj_remove_style_all(o);
    lv_obj_set_scrollable(o, false);
    lv_obj_set_clickable(o, false);
    lv_obj_set_style_pad_all(o, 0, 0);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
}

static void background(lv_obj_t *o, uint32_t rgb)
{
    lv_obj_set_style_bg_color(o, lv_color_hex(rgb), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
}

static void visible(lv_obj_t *o, bool show)
{
    if(lv_obj_is_hidden(o) == show)
    {
        lv_obj_set_hidden(o, !show);
    }
}

static lv_obj_t *panel(lv_obj_t *parent, int x, int y, int w, int h,
    uint32_t color, bool interactive)
{
    lv_obj_t *o = interactive ? lv_button_create(parent) : lv_obj_create(parent);
    if(!o)
    {
        return NULL;
    }
    plain(o, x, y, w, h);
    background(o, color);
    lv_obj_set_style_radius(o, 5, 0);
    lv_obj_set_style_border_width(o, 1, 0);
    lv_obj_set_style_border_color(o, lv_color_hex(0x95664a), 0);
    return o;
}

static lv_obj_t *label(lv_obj_t *parent, int x, int y, const char *text, uint32_t color, bool big)
{
    lv_obj_t *o = lv_label_create(parent);
    if(!o)
    {
        return NULL;
    }
    lv_obj_set_clickable(o, false);
    lv_obj_set_style_text_font(o, big ? &lv_font_montserrat_24 : &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(o, lv_color_hex(color), 0);
    lv_label_set_text(o, text);
    lv_obj_set_pos(o, x, y);
    return o;
}

static lv_obj_t *image(lv_obj_t *parent, const lv_image_dsc_t *src, int x, int y)
{
    lv_obj_t *o = lv_image_create(parent);
    if(!o)
    {
        return NULL;
    }
    plain(o, x, y, src->header.w, src->header.h);
    lv_image_set_src(o, src);
    return o;
}

static bool make_stroke(lv_obj_t *parent, stroke *s, uint32_t color, int width)
{
    s->object = lv_line_create(parent);
    if(!s->object)
    {
        return false;
    }
    plain(s->object, 0, 0, 1, 1);
    lv_obj_set_style_line_width(s->object, width, 0);
    lv_obj_set_style_line_color(s->object, lv_color_hex(color), 0);
    lv_obj_set_style_line_opa(s->object, LV_OPA_COVER, 0);
    lv_obj_set_style_line_rounded(s->object, true, 0);
    visible(s->object, false);
    return true;
}

static void set_stroke(stroke *s, const lv_point_precise_t *p, unsigned n)
{
    int minx = (int)p[0].x, miny = (int)p[0].y, maxx = minx, maxy = miny;
    for(unsigned i = 1; i < n; i++)
    {
        if(p[i].x < minx)
        {
            minx = (int)p[i].x;
        }
        if(p[i].x > maxx)
        {
            maxx = (int)p[i].x;
        }
        if(p[i].y < miny)
        {
            miny = (int)p[i].y;
        }
        if(p[i].y > maxy)
        {
            maxy = (int)p[i].y;
        }
    }
    // Padding includes the line caps; invalidate BEFORE modifying borrowed point data.
    lv_obj_invalidate(s->object);
    for(unsigned i = 0; i < n; i++)
    {
        s->points[i] = (lv_point_precise_t){p[i].x - minx + 5, p[i].y - miny + 5};
    }
    lv_obj_set_pos(s->object, minx - 5, miny - 5);
    lv_obj_set_size(s->object, maxx - minx + 11, maxy - miny + 11);
    lv_line_set_points(s->object, s->points, n);
    visible(s->object, true);
    lv_obj_invalidate(s->object);
}

static void update_wand(void)
{
    if(scene.aim_x == previous_aim_x && scene.aim_y == previous_aim_y)
    {
        return;
    }
    previous_aim_x = scene.aim_x;
    previous_aim_y = scene.aim_y;
    const lv_point_precise_t a[] =
    {
        {KCT_WITCH_BOLT_X, KCT_WITCH_BOLT_Y},
        {KCT_WITCH_BOLT_X + scene.aim_x / 3, KCT_WITCH_BOLT_Y + scene.aim_y / 3}
    };
    set_stroke(&wand, a, 2);
    set_stroke(&wand_core, a, 2);
    const lv_point_precise_t b[] = {a[1],
        {KCT_WITCH_BOLT_X + scene.aim_x, KCT_WITCH_BOLT_Y + scene.aim_y}};
    set_stroke(&aim, b, 2);
}

static uint32_t random_step(uint32_t *state)
{
    *state = *state * 1664525u + 1013904223u;
    return *state;
}

static int jitter(uint32_t *state, int radius)
{
    return (int)(random_step(state) % (unsigned)(2 * radius + 1)) - radius;
}

static void hide_bolt(void)
{
    for(unsigned i = 0; i < 6; i++)
    {
        visible(bolt[i].object, false);
    }
    for(unsigned i = 0; i < 8; i++)
    {
        visible(sparks[i].object, false);
    }
    previous_effect_tick = UINT64_MAX;
}

static void update_bolt(void)
{
    const uint64_t elapsed = scene.now_microseconds - scene.phase_microseconds;
    const bool impact = scene.phase == KCT_WITCH_RESULT && scene.outcome == KCT_WITCH_HIT &&
        elapsed < 100000u;
    const bool active = scene.phase == KCT_WITCH_FLIGHT || impact;
    if(!active)
    {
        hide_bolt();
        return;
    }
    int sx = KCT_WITCH_BOLT_X, sy = KCT_WITCH_BOLT_Y;
    const int ex = impact ? scene.hit_target_x : scene.bolt_x,
        ey = impact ? KCT_WITCH_TARGET_Y : scene.bolt_y;
    // Start at the actual wand tip when the leading edge has passed it.
    int dx = ex - sx, dy = ey - sy;
    if(dx * dx + dy * dy > 18 * 18)
    {
        sx += scene.aim_x / 3;
        sy += scene.aim_y / 3;
    }
    const uint64_t tick = scene.now_microseconds / 35000u;
    if(tick == previous_effect_tick && ex == previous_end_x && ey == previous_end_y)
    {
        return;
    }
    previous_effect_tick = tick;
    previous_end_x = ex;
    previous_end_y = ey;
    dx = ex - sx;
    dy = ey - sy;
    int length = 1;
    while(length * length < dx * dx + dy * dy)
    {
        length++;
    }
    uint32_t rng = (uint32_t)tick ^ 0x561a2b9du;
    lv_point_precise_t p[7];
    for(int i = 0; i < 7; i++)
    {
        const int offset = (i == 0 || i == 6) ? 0 : jitter(&rng, 9);
        p[i] = (lv_point_precise_t){sx + dx * i / 6 - dy * offset / length,
            sy + dy * i / 6 + dx * offset / length};
    }
    set_stroke(&bolt[0], p, 7);
    set_stroke(&bolt[1], p, 7);
    for(int branch = 0; branch < 2; branch++)
    {
        const int at = 2 + branch * 2, side = branch ? -1 : 1;
        lv_point_precise_t fork[4];
        fork[0] = p[at];
        for(int j = 1; j < 4; j++)
        {
            int spread = side * j * 8 + jitter(&rng, 3);
            fork[j] = (lv_point_precise_t){p[at].x + dx * j / 12 - dy * spread / length,
                p[at].y + dy * j / 12 + dx * spread / length};
        }
        set_stroke(&bolt[2 + branch * 2], fork, 4);
        set_stroke(&bolt[3 + branch * 2], fork, 4);
    }
    for(int i = 0; i < 8; i++)
    {
        const int k = 1 + i % 6;
        int x = (int)p[k].x + jitter(&rng, 13), y = (int)p[k].y + jitter(&rng, 12);
        const lv_point_precise_t spark[] = {{x, y}, {x + jitter(&rng, 5), y - 2 - jitter(&rng, 3)}};
        set_stroke(&sparks[i], spark, 2);
    }
}

static void update_scene(void)
{
    for(unsigned i = 0; i < KCT_WITCH_TARGETS; i++)
    {
        if(previous_x[i] != scene.target_positions[i])
        {
            lv_obj_set_pos(targets[i], scene.target_positions[i] - 19,
                KCT_WITCH_TARGET_Y - 20);
            previous_x[i] = scene.target_positions[i];
        }
        if(previous_destroyed[i] != scene.destroyed[i])
        {
            visible(targets[i], !scene.destroyed[i]);
            previous_destroyed[i] = scene.destroyed[i];
        }
    }
    update_wand();
    visible(aim.object, scene.phase == KCT_WITCH_READY || scene.phase == KCT_WITCH_CHARGING);
    const bool charging = scene.phase == KCT_WITCH_CHARGING;
    if(charging && previous_glow_power != (int)scene.power)
    {
        const int r = 3 + (int)scene.power / 12;
        lv_obj_set_size(charge_glow, 2 * r + 1, 2 * r + 1);
        lv_obj_set_pos(charge_glow, KCT_WITCH_BOLT_X + scene.aim_x / 3 - r,
            KCT_WITCH_BOLT_Y + scene.aim_y / 3 - r);
        lv_obj_set_style_bg_opa(charge_glow, (lv_opa_t)(110u + scene.power), 0);
        previous_glow_power = (int)scene.power;
    }
    visible(charge_glow, charging);
    if(!charging)
    {
        previous_glow_power = -1;
    }
    update_bolt();
    const int frame = kct_guition_witch_explosion_frame(&scene);
    if(frame >= 0)
    {
        if(frame != displayed_explosion)
        {
            lv_image_set_src(explosion, explosions[frame]);
        }
        if(previous_explosion_x != scene.hit_target_x)
        {
            lv_obj_set_pos(explosion, scene.hit_target_x - 44, KCT_WITCH_TARGET_Y - 44);
            previous_explosion_x = scene.hit_target_x;
        }
    }
    visible(explosion, frame >= 0);
    displayed_explosion = frame;
    if(previous_score != scene.score)
    {
        lv_label_set_text_fmt(score, "BLASTS %u", scene.score);
        previous_score = scene.score;
    }
    if(previous_attempts != scene.attempts)
    {
        lv_label_set_text_fmt(spells, "SPELLS %u", KCT_WITCH_SHOTS - scene.attempts);
        for(unsigned i = 0; i < KCT_WITCH_SHOTS; i++)
        {
            background(shot_markers[i], scene.shots[i] == KCT_WITCH_PENDING ? 0x89759c :
                scene.shots[i] == KCT_WITCH_HIT ? 0x73d19a : 0xe4765f);
        }
        previous_attempts = scene.attempts;
    }
    if(previous_power != (int)scene.power)
    {
        lv_bar_set_value(charge, (int)scene.power, LV_ANIM_OFF);
        lv_label_set_text_fmt(charge_label, "CHARGE %u%%", scene.power);
        previous_power = (int)scene.power;
    }
    if(previous_phase != (int)scene.phase || previous_outcome != (int)scene.outcome)
    {
        const char *b = "CAST", *h = "AIM / HOLD CAST", *m = NULL;
        uint32_t color = 0x654082;
        switch(scene.phase)
        {
            case KCT_WITCH_CHARGING:
                b = "RELEASE";
                h = "RELEASE TO CAST";
                color = 0xa04b2e;
                break;
            case KCT_WITCH_FLIGHT:
                h = "LIGHTNING!";
                color = 0x3b304c;
                break;
            case KCT_WITCH_RESULT:
                h = "NEXT SPELL";
                color = 0x3b304c;
                switch(scene.outcome)
                {
                    case KCT_WITCH_HIT:
                        m = "PUMPKIN EXPLODED!";
                        break;
                    case KCT_WITCH_WEAK:
                        m = "SPARK TOO WEAK";
                        break;
                    case KCT_WITCH_MISS:
                        m = "SPELL MISSED";
                        break;
                    case KCT_WITCH_SHORT:
                        m = "SPELL FIZZLED";
                        break;
                    default:
                        break;
                }
                break;
            case KCT_WITCH_FINISHED:
                b = "REPLAY";
                h = "ROUND COMPLETE";
                lv_label_set_text_fmt(result_label, scene.score == KCT_WITCH_SHOTS ?
                    "WICKED! %u / 3" : "FINAL SCORE %u / 3", scene.score);
                m = "";
                break;
            default:
                break;
        }
        lv_label_set_text(button_label, b);
        lv_obj_center(button_label);
        lv_label_set_text(hint, h);
        background(button, color);
        if(m && scene.phase != KCT_WITCH_FINISHED)
        {
            lv_label_set_text(result_label, m);
        }
        lv_obj_center(result_label);
        visible(result_panel, m != NULL);
        previous_phase = (int)scene.phase;
        previous_outcome = (int)scene.outcome;
    }
    bool available = witch_audio_available();
    if(available != audio_status || muted != previous_mute)
    {
        lv_label_set_text(sound_label, !available ? "NO SND" : muted ? "MUTED" : "SOUND");
        lv_obj_center(sound_label);
        audio_status = available;
        previous_mute = muted;
    }
}

static esp_err_t create_screen(void)
{
    lv_obj_t *screen = lv_display_get_screen_active(graphics.lvgl_display);
    if(!screen)
    {
        return ESP_ERR_INVALID_STATE;
    }
    lv_obj_remove_style_all(screen);
    lv_obj_set_scrollable(screen, false);
    lv_obj_set_style_pad_all(screen, 0, 0);
    background(screen, 0x191526);
    if(!image(screen, &kct_witch_stall, 0, 34))
    {
        return ESP_ERR_NO_MEM;
    }
    for(unsigned i = 0; i < KCT_WITCH_TARGETS; i++)
    {
        targets[i] = image(screen, pumpkins[i % 4], scene.target_positions[i] - 19,
            KCT_WITCH_TARGET_Y - 20);
        if(!targets[i])
        {
            return ESP_ERR_NO_MEM;
        }
        previous_x[i] = scene.target_positions[i];
    }
    if(!image(screen, &kct_witch_witch, 146, 138))
    {
        return ESP_ERR_NO_MEM;
    }
    if(!make_stroke(screen, &wand, 0x442431, 6) || !make_stroke(screen, &wand_core, 0xe5bd73, 2) ||
        !make_stroke(screen, &aim, 0x87c6ce, 1))
    {
        return ESP_ERR_NO_MEM;
    }
    charge_glow = lv_obj_create(screen);
    if(!charge_glow)
    {
        return ESP_ERR_NO_MEM;
    }
    plain(charge_glow, 0, 0, 7, 7);
    background(charge_glow, 0xa7f8ff);
    lv_obj_set_style_radius(charge_glow, LV_RADIUS_CIRCLE, 0);
    visible(charge_glow, false);
    for(unsigned i = 0; i < 6; i++)
    {
        if(!make_stroke(screen, &bolt[i], i % 2 ? 0xe3ffff : 0x595af3, i % 2 ? 2 : 6))
        {
            return ESP_ERR_NO_MEM;
        }
    }
    for(unsigned i = 0; i < 8; i++)
    {
        if(!make_stroke(screen, &sparks[i], i % 2 ? 0xffd77b : 0x9deeff, 2))
        {
            return ESP_ERR_NO_MEM;
        }
    }
    explosion = image(screen, explosions[0], 0, 0);
    if(!explosion)
    {
        return ESP_ERR_NO_MEM;
    }
    visible(explosion, false);
    result_panel = panel(screen, 110, 135, 260, 28, 0x281d38, false);
    if(!result_panel)
    {
        return ESP_ERR_NO_MEM;
    }
    result_label = label(result_panel, 0, 0, "", 0xffe0a0, false);
    if(!result_label)
    {
        return ESP_ERR_NO_MEM;
    }
    visible(result_panel, false);
    lv_obj_t *header = panel(screen, 0, 0, 480, 34, 0x221a31, false);
    lv_obj_t *footer = panel(screen, 0, 232, 480, 40, 0x221a31, false);
    if(!header || !footer)
    {
        return ESP_ERR_NO_MEM;
    }
    score = label(header, 7, 3, "BLASTS 0", 0xffc982, false);
    spells = label(header, 100, 3, "SPELLS 3", 0xf2e6ff, false);
    if(!label(header, 201, 10, "WITCH BLAST", 0xecc78e, false))
    {
        return ESP_ERR_NO_MEM;
    }
    for(unsigned i = 0; i < KCT_WITCH_SHOTS; i++)
    {
        shot_markers[i] = panel(header, 110 + (int)i * 16, 22, 11, 7, 0x89759c, false);
        if(!shot_markers[i])
        {
            return ESP_ERR_NO_MEM;
        }
    }
    lv_obj_t *mute_button = panel(header, 340, 3, 55, 28, 0x41334f, true);
    if(!mute_button)
    {
        return ESP_ERR_NO_MEM;
    }
    sound_label = label(mute_button, 0, 0, "NO SND", 0xe5d7f2, false);
    fps = label(header, 403, 10, "FPS 0", 0xdfd2ec, false);
    charge_label = label(footer, 7, 0, "CHARGE 0%", 0xf4d2a4, false);
    charge = lv_bar_create(footer);
    if(!charge)
    {
        return ESP_ERR_NO_MEM;
    }
    plain(charge, 7, 21, 176, 12);
    background(charge, 0x483253);
    lv_obj_set_style_bg_color(charge, lv_color_hex(0x97ecbb), LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(charge, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_bar_set_range(charge, 0, 100);
    hint = label(footer, 190, 14, "DRAG TO AIM", 0xdfd2ec, false);
    button = panel(footer, 354, 2, 122, 34, 0x654082, true);
    if(!button)
    {
        return ESP_ERR_NO_MEM;
    }
    button_label = label(button, 0, 0, "CAST", 0xffffff, false);
    if(!score || !spells || !sound_label || !fps || !charge_label || !hint || !button_label)
    {
        return ESP_ERR_NO_MEM;
    }
    lv_obj_center(sound_label);
    lv_obj_center(button_label);
    update_scene();
    return ESP_OK;
}

static void animate(lv_timer_t *timer)
{
    (void)timer;
    kct_guition_witch_scene_advance(&scene, kct_timer_now());
    update_scene();
    publish_audio();
}

static esp_err_t run(kct_timer *timer)
{
    for(;;)
    {
        kct_lvgl_system_fps_meter_begin(&fps_meter, (int64_t)kct_timer_now());
        uint32_t delay = 1;
        esp_err_t e = kct_lvgl_system_process_with_extended_delay(&graphics, &delay);
        if(e != ESP_OK)
        {
            return e;
        }
        e = kct_lvgl_system_complete_flush(&graphics);
        if(e != ESP_OK)
        {
            return e;
        }
        if(kct_lvgl_system_fps_meter_finish(&fps_meter, (int64_t)kct_timer_now()))
        {
            lv_label_set_text_fmt(fps, "FPS %" PRIu32, fps_meter.frames_per_second);
        }
        e = kct_timer_wait_until(timer, kct_timer_now() + (uint64_t)delay * 1000u);
        if(e != ESP_OK)
        {
            return e;
        }
    }
}

void app_main(void)
{
    kct_timer *timer = NULL;
    lv_timer_t *animation = NULL;
    bool session_attempted = false;
    esp_err_t e = kct_guition_validate_profile();
    if(e == ESP_OK)
    {
        session_attempted = true;
        e = kct_device_session_initialize_from_build_profile(&session, false);
    }
    if(e == ESP_OK && (session.touch_display.detected_touch_controller !=
        KCT_TOUCH_CONTROLLERS_CONTROLLER_GT911 ||
        session.touch_display.detected_touch_i2c_address != 0x5du ||
        !session.touch_display.touch_i2c_device_handle))
    {
        e = ESP_ERR_INVALID_STATE;
    }
    if(e == ESP_OK)
    {
        e = kct_lvgl_system_initialize_touch_display(&graphics, &session.touch_display);
    }
    if(e == ESP_OK)
    {
        e = kct_timer_create(&timer, KCT_TIMER_ESP);
    }
    if(e == ESP_OK)
    {
        kct_guition_witch_scene_initialize(&scene, kct_timer_now());
        (void)witch_audio_start();
        lv_indev_set_read_cb(graphics.lvgl_input, kct_read_touch);
        lv_display_add_event_cb(graphics.lvgl_display, kct_refresh_event,
            LV_EVENT_REFR_START, NULL);
        lv_display_add_event_cb(graphics.lvgl_display, kct_refresh_event,
            LV_EVENT_RENDER_START, NULL);
        lv_display_add_event_cb(graphics.lvgl_display, kct_refresh_event,
            LV_EVENT_REFR_READY, NULL);
        e = create_screen();
    }
    if(e == ESP_OK)
    {
        animation = lv_timer_create(animate, 16u, NULL);
        if(!animation)
        {
            e = ESP_ERR_NO_MEM;
        }
    }
    if(e == ESP_OK)
    {
        puts("Witch Pumpkin Blast: drag to aim, hold CAST, release to fire.");
        e = run(timer);
    }
    fprintf(stderr, "Witch Pumpkin Blast stopped: %s\n", esp_err_to_name(e));
    if(animation)
    {
        lv_timer_delete(animation);
    }
    witch_audio_stop();
    if(timer)
    {
        (void)kct_timer_delete(&timer);
    }
    if(graphics.initialized && kct_lvgl_system_deinitialize(&graphics) != ESP_OK)
    {
        return;
    }
    if(session_attempted)
    {
        (void)kct_device_session_deinitialize(&session);
    }
}

// End of file.
