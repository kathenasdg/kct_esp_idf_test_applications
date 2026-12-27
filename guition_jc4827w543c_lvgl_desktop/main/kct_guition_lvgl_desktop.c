///
/// @file kct_guition_lvgl_desktop.c
///
/// @brief Native LVGL 9 black-and-gold desktop and hardware integration test.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_err.h"
#include "esp_heap_caps.h"
#include "esp_memory_utils.h"
#include "esp_timer.h"
#include "kct_timers.h"
#include "driver/gptimer.h"
#include "driver/gpio.h"
#include "driver/i2c_master.h"

#include "kct_lvgl_system_events.h"
#include "kct_device_configuration.h"
#include "kct_device_session.h"
#include "kct_lvgl_system.h"
#include "kct_lvgl_system_fps_meter.h"
#include "kct_guition_lvgl_terminal.h"

enum
{
    KCT_DESKTOP,
    KCT_CONTROLS,
    KCT_LISTS,
    KCT_CHARTS,
    KCT_TERMINAL,
    KCT_CANVAS,
    KCT_SYSTEM,
    KCT_PAGE_COUNT,
    KCT_CANVAS_WIDTH = 448,
    KCT_CANVAS_HEIGHT = 144
};

static kct_device_session session = {0};
static kct_lvgl_system graphics = {0};
static kct_lvgl_system_fps_meter fps_meter = {0};

#if KCT_DESKTOP_GPTIMER_FPS
static gptimer_handle_t fps_timer = NULL;
static bool timer_enabled;
static bool timer_running;
#endif

#if KCT_DESKTOP_TOUCH_IRQ
static kct_lvgl_system_event touch_wake;
static bool touch_service_owned, touch_handler_added;
static bool touch_irq_active;
#endif

static lv_obj_t *pages[KCT_PAGE_COUNT];
static lv_obj_t *launcher[KCT_PAGE_COUNT - 1];
static lv_obj_t *title_label, *fps_label, *home_button, *orbit_dot;
static lv_obj_t *counter_label, *slider, *progress, *slider_label, *radio[3];
static lv_obj_t *spinbox, *dialog, *chart, *gauge, *chart_toggle;
static lv_obj_t *chart_toggle_label, *terminal_input, *terminal_output, *keyboard;
static lv_obj_t *canvas, *system_label, *touch_label, *canvas_palette[4];
static lv_chart_series_t *series;
static uint8_t *canvas_buffer;
static char terminal_history[1536] = "KCT LVGL terminal. Type HELP.\n";
static uint32_t click_count, touch_count;
static unsigned int current_page, colour_index, chart_sample;
static bool chart_running = true, bar_chart, touch_pressed, drawing;
static lv_point_t touch_point, previous_draw;
static uint64_t application_start;
static uint32_t chart_last_ms, system_last_ms;
static unsigned int last_orbit_index = 64u;
static esp_err_t touch_error = ESP_OK;
static const uint32_t palette[] = {0xd4af37, 0xffe5a0, 0xffffff, 0x050505};
static const char *const page_titles[] = {"DESKTOP", "CONTROLS", "LISTS", "CHARTS", "TERMINAL", "CANVAS", "SYSTEM"};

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
        touch_configuration.i2c_address != 0x5du || touch_configuration.screen_width_pixels != 480u ||
        touch_configuration.screen_height_pixels != 272u)
    {
        return ESP_ERR_INVALID_STATE;
    }
    return ESP_OK;
}

/// @brief Configure a dedicated, free-running 1 MHz ESP32 Timer Group counter.
static esp_err_t kct_fps_timer_start(void)
{
#if KCT_DESKTOP_GPTIMER_FPS
    const gptimer_config_t configuration =
    {
        .clk_src = GPTIMER_CLK_SRC_DEFAULT,
        .direction = GPTIMER_COUNT_UP,
        .resolution_hz = 1000000u
    };
    esp_err_t result = gptimer_new_timer(&configuration, &fps_timer);
    if(result != ESP_OK)
        return result;
    uint32_t resolution = 0u;
    result = gptimer_get_resolution(fps_timer, &resolution);
    if(result != ESP_OK)
        return result;
    if(resolution != 1000000u)
        return ESP_ERR_INVALID_STATE;
    result = gptimer_enable(fps_timer);
    if(result != ESP_OK)
        return result;
    timer_enabled = true;
    result = gptimer_start(fps_timer);
    timer_running = result == ESP_OK;
    return result;
#else
    return ESP_OK;
#endif
}

static esp_err_t kct_fps_now(uint64_t *count)
{
#if KCT_DESKTOP_GPTIMER_FPS
    return gptimer_get_raw_count(fps_timer, count);
#else
    *count = kct_timer_now();
    return ESP_OK;
#endif
}

/// @brief Observe render events, not timer callbacks or individual flush areas.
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

/// @brief Retain the last GT911 contact state if no fresh report is available.
static void kct_read_touch(lv_indev_t *input, lv_indev_data_t *data)
{
    (void)input;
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
            bool pressed = false;
            for(size_t index = 0u; index < count; index++)
            {
                if(points[index].is_pressed)
                {
                    touch_point.x = points[index].x_position;
                    touch_point.y = points[index].y_position;
                    pressed = true;
                    break;
                }
            }
            if(pressed && !touch_pressed)
                touch_count++;
            touch_pressed = pressed;
        }
    }
    if(result != ESP_OK)
        touch_pressed = false;
    if(result != touch_error)
    {
        printf("Touch: %s\n", esp_err_to_name(result));
        touch_error = result;
    }
    data->point = touch_point;
    data->state = touch_pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

static lv_color_t kct_gold(void)
{
    return lv_color_hex(0xd4af37);
}

static lv_obj_t *kct_label(lv_obj_t *parent, const char *text, int x, int y)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_color(label, lv_color_hex(0xffe5a0), 0);
    lv_obj_set_pos(label, x, y);
    return label;
}

static lv_obj_t *kct_button(lv_obj_t *parent, const char *text, int x, int y, int width, int height,
    lv_event_cb_t callback)
{
    lv_obj_t *button = lv_button_create(parent);
    lv_obj_set_pos(button, x, y);
    lv_obj_set_size(button, width, height);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x202020), 0);
    lv_obj_set_style_border_color(button, kct_gold(), 0);
    lv_obj_set_style_border_width(button, 1, 0);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x66501e), LV_STATE_PRESSED);
    lv_obj_t *label = kct_label(button, text, 0, 0);
    lv_obj_center(label);
    if(callback != NULL)
        lv_obj_add_event_cb(button, callback, LV_EVENT_CLICKED, NULL);
    return button;
}

static void kct_show_page(unsigned int page)
{
    if(page >= KCT_PAGE_COUNT)
        return;
    lv_obj_set_hidden(pages[current_page], true);
    current_page = page;
    lv_obj_set_hidden(pages[page], false);
    lv_label_set_text(title_label, page_titles[page]);
}

static void kct_navigation(lv_event_t *event)
{
    lv_obj_t *target = lv_event_get_current_target_obj(event);
    if(target == home_button)
        kct_show_page(KCT_DESKTOP);
    for(unsigned int index = 0u; index < KCT_PAGE_COUNT - 1u; index++)
    {
        if(target == launcher[index])
            kct_show_page(index + 1u);
    }
}

static void kct_create_launcher(lv_obj_t *parent)
{
    lv_obj_t *ring = lv_obj_create(parent);
    lv_obj_remove_style_all(ring);
    lv_obj_set_pos(ring, 163, 29);
    lv_obj_set_size(ring, 154, 154);
    lv_obj_set_style_radius(ring, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(ring, 2, 0);
    lv_obj_set_style_border_color(ring, lv_color_hex(0x655020), 0);
    lv_obj_set_clickable(ring, false);
    lv_obj_set_scrollable(ring, false);
    // Rotate the six positions by 30 degrees to leave space above and below.
    const int x[] = {202, 278, 316, 278, 202, 164};
    const int y[] = {40, 40, 106, 172, 172, 106};
    const char *const launcher_titles[] = {"Controls", "Lists", "Charts", "Terminal", "Canvas", "System"};
    const int icon_diameter = 72;
    const int label_width = 56;
    for(unsigned int index = 0u; index < KCT_PAGE_COUNT - 1u; index++)
    {
        lv_obj_t *button = kct_button(parent, launcher_titles[index], x[index] - icon_diameter / 2,
            y[index] - icon_diameter / 2, icon_diameter, icon_diameter, kct_navigation);
        launcher[index] = button;
        lv_obj_set_style_radius(button, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_border_width(button, 2, 0);
        lv_obj_set_style_pad_all(button, 0, 0);
        lv_obj_set_style_shadow_width(button, 0, 0);
        lv_obj_set_scrollable(button, false);

        // Centre the complete text inside the circle, with space for the border.
        lv_obj_t *label = lv_obj_get_child(button, 0);
        lv_obj_set_style_text_font(label, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_letter_space(label, 0, 0);
        lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_pad_all(label, 0, 0);
        lv_obj_set_width(label, label_width);
        lv_obj_center(label);
    }
    lv_obj_t *core = kct_label(parent, "KCT", 0, 0);
    lv_obj_align(core, LV_ALIGN_CENTER, 0, 0);
    orbit_dot = lv_obj_create(parent);
    lv_obj_remove_style_all(orbit_dot);
    lv_obj_set_size(orbit_dot, 7, 7);
    lv_obj_set_style_radius(orbit_dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(orbit_dot, kct_gold(), 0);
    lv_obj_set_style_bg_opa(orbit_dot, LV_OPA_COVER, 0);
    lv_obj_set_clickable(orbit_dot, false);
    lv_obj_set_scrollable(orbit_dot, false);
    kct_label(parent, "TOUCH AN\nAPP ICON", 12, 24);
    kct_label(parent, "ESP32-S3\n480 x 272", 370, 24);
}

static void kct_count_click(lv_event_t *event)
{
    (void)event;
    click_count++;
    lv_label_set_text_fmt(counter_label, "Clicks: %" PRIu32, click_count);
}

static void kct_slider_changed(lv_event_t *event)
{
    (void)event;
    const int32_t value = lv_slider_get_value(slider);
    lv_bar_set_value(progress, value, LV_ANIM_OFF);
    lv_label_set_text_fmt(slider_label, "Value: %" PRId32 "%%", value);
}

static void kct_radio_changed(lv_event_t *event)
{
    lv_obj_t *target = lv_event_get_current_target_obj(event);
    for(unsigned int index = 0u; index < 3u; index++)
    {
        if(radio[index] == target)
            lv_obj_add_state(radio[index], LV_STATE_CHECKED);
        else
            lv_obj_remove_state(radio[index], LV_STATE_CHECKED);
    }
}

static void kct_spin_changed(lv_event_t *event)
{
    lv_obj_t *target = lv_event_get_current_target_obj(event);
    if(lv_obj_get_x(target) < lv_obj_get_x(spinbox))
        lv_spinbox_decrement(spinbox);
    else
        lv_spinbox_increment(spinbox);
}

static void kct_dialog_close(lv_event_t *event)
{
    (void)event;
    lv_obj_set_hidden(dialog, true);
}

static void kct_dialog_open(lv_event_t *event)
{
    (void)event;
    lv_obj_set_hidden(dialog, false);
    lv_obj_move_foreground(dialog);
}

static void kct_create_controls(lv_obj_t *parent)
{
    kct_button(parent, "PUSH", 10, 8, 100, 33, kct_count_click);
    counter_label = kct_label(parent, "Clicks: 0", 120, 17);
    lv_obj_t *checkbox = lv_checkbox_create(parent);
    lv_checkbox_set_text(checkbox, "Check");
    lv_obj_set_pos(checkbox, 12, 50);
    lv_obj_t *toggle = lv_switch_create(parent);
    lv_obj_set_pos(toggle, 155, 48);
    lv_obj_set_size(toggle, 55, 26);
    const char *choices[] = {"A", "B", "C"};
    for(unsigned int index = 0u; index < 3u; index++)
    {
        radio[index] = lv_checkbox_create(parent);
        lv_checkbox_set_text(radio[index], choices[index]);
        lv_obj_set_pos(radio[index], 248 + (int)index * 70, 13);
        lv_obj_set_style_radius(radio[index], LV_RADIUS_CIRCLE, LV_PART_INDICATOR);
        lv_obj_add_event_cb(radio[index], kct_radio_changed, LV_EVENT_VALUE_CHANGED, NULL);
    }
    lv_obj_add_state(radio[0], LV_STATE_CHECKED);
    slider = lv_slider_create(parent);
    lv_obj_set_pos(slider, 18, 96);
    lv_obj_set_size(slider, 180, 12);
    lv_slider_set_range(slider, 0, 100);
    lv_slider_set_value(slider, 35, LV_ANIM_OFF);
    lv_obj_add_event_cb(slider, kct_slider_changed, LV_EVENT_VALUE_CHANGED, NULL);
    slider_label = kct_label(parent, "Value: 35%", 12, 114);
    progress = lv_bar_create(parent);
    lv_obj_set_pos(progress, 15, 140);
    lv_obj_set_size(progress, 190, 15);
    lv_bar_set_value(progress, 35, LV_ANIM_OFF);
    lv_obj_t *dropdown = lv_dropdown_create(parent);
    lv_dropdown_set_options(dropdown, "Gold\nSilver\nBronze");
    lv_obj_set_pos(dropdown, 245, 43);
    lv_obj_set_size(dropdown, 210, 36);
    lv_obj_t *roller = lv_roller_create(parent);
    lv_roller_set_options(roller, "Low\nMedium\nHigh\nMaximum", LV_ROLLER_MODE_NORMAL);
    lv_roller_set_visible_row_count(roller, 2);
    lv_obj_set_pos(roller, 245, 85);
    lv_obj_set_width(roller, 210);
    spinbox = lv_spinbox_create(parent);
    lv_spinbox_set_range(spinbox, 0, 99);
    lv_spinbox_set_digit_format(spinbox, 2, 0);
    lv_obj_set_pos(spinbox, 58, 166);
    lv_obj_set_size(spinbox, 98, 34);
    kct_button(parent, "-", 10, 166, 42, 34, kct_spin_changed);
    kct_button(parent, "+", 162, 166, 42, 34, kct_spin_changed);
    kct_button(parent, "DIALOG", 245, 166, 130, 34, kct_dialog_open);
    lv_obj_t *led = lv_led_create(parent);
    lv_obj_set_pos(led, 406, 170);
    lv_obj_set_size(led, 25, 25);
    lv_led_set_color(led, kct_gold());
    lv_led_on(led);
    dialog = lv_obj_create(parent);
    lv_obj_set_pos(dialog, 0, 0);
    lv_obj_set_size(dialog, 480, 212);
    lv_obj_set_style_bg_color(dialog, lv_color_hex(0x080808), 0);
    lv_obj_set_style_bg_opa(dialog, LV_OPA_COVER, 0);
    lv_obj_set_scrollable(dialog, false);
    kct_label(dialog, "CONFIRMATION DIALOG", 115, 50);
    kct_label(dialog, "Both buttons dismiss this test dialog.", 55, 83);
    kct_button(dialog, "OK", 115, 130, 100, 36, kct_dialog_close);
    kct_button(dialog, "CANCEL", 250, 130, 100, 36, kct_dialog_close);
    lv_obj_set_hidden(dialog, true);
}

static void kct_create_lists(lv_obj_t *parent)
{
    lv_obj_t *tabs = lv_tabview_create(parent);
    lv_obj_set_size(tabs, 480, 212);
    lv_tabview_set_tab_bar_size(tabs, 34);
    lv_obj_t *list_tab = lv_tabview_add_tab(tabs, "LIST");
    lv_obj_t *table_tab = lv_tabview_add_tab(tabs, "TABLE");
    // Compose a scrollable list from a flex column and checkable buttons.
    lv_obj_t *list = lv_obj_create(list_tab);
    lv_obj_set_size(list, 440, 150);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scrollable(list, true);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_style_pad_all(list, 6, 0);
    lv_obj_set_style_pad_row(list, 4, 0);
    const char *items[] =
        {"Display", "Touch", "Timer", "Button", "Slider", "Chart", "Canvas", "Keyboard", "Table", "Dropdown"};
    for(unsigned int index = 0u; index < sizeof(items) / sizeof(items[0]); index++)
    {
        lv_obj_t *button = lv_button_create(list);
        lv_obj_set_size(button, lv_pct(100), 32);
        lv_obj_set_checkable(button, true);
        lv_obj_set_scrollable(button, false);
        lv_obj_set_style_bg_color(button, lv_color_hex(0x202020), 0);
        lv_obj_set_style_bg_color(button, lv_color_hex(0x66501e), LV_STATE_CHECKED);
        lv_obj_set_style_border_color(button, kct_gold(), 0);
        lv_obj_set_style_border_width(button, 1, 0);
        lv_obj_t *label = kct_label(button, items[index], 0, 0);
        lv_obj_align(label, LV_ALIGN_LEFT_MID, 0, 0);
    }
    lv_obj_t *table = lv_table_create(table_tab);
    lv_table_set_column_count(table, 2);
    lv_table_set_column_width(table, 0, 210);
    lv_table_set_column_width(table, 1, 210);
    lv_table_set_cell_value(table, 0, 0, "COMPONENT");
    lv_table_set_cell_value(table, 0, 1, "STATUS");
    for(unsigned int index = 0u; index < 10u; index++)
    {
        lv_table_set_cell_value(table, index + 1u, 0, items[index]);
        lv_table_set_cell_value(table, index + 1u, 1, "Demo");
    }
    lv_obj_set_size(table, 440, 150);
}

static void kct_chart_pause(lv_event_t *event)
{
    (void)event;
    chart_running = !chart_running;
    lv_label_set_text(chart_toggle_label, chart_running ? "PAUSE" : "RESUME");
}

static void kct_chart_type(lv_event_t *event)
{
    (void)event;
    bar_chart = !bar_chart;
    lv_chart_set_type(chart, bar_chart ? LV_CHART_TYPE_BAR : LV_CHART_TYPE_LINE);
    lv_chart_refresh(chart);
}

static void kct_create_charts(lv_obj_t *parent)
{
    chart = lv_chart_create(parent);
    lv_obj_set_pos(chart, 10, 10);
    lv_obj_set_size(chart, 292, 149);
    lv_chart_set_type(chart, LV_CHART_TYPE_LINE);
    lv_chart_set_point_count(chart, 24);
    lv_chart_set_axis_range(chart, LV_CHART_AXIS_PRIMARY_Y, 0, 100);
    series = lv_chart_add_series(chart, kct_gold(), LV_CHART_AXIS_PRIMARY_Y);
    gauge = lv_arc_create(parent);
    lv_obj_set_pos(gauge, 320, 15);
    lv_obj_set_size(gauge, 140, 140);
    lv_arc_set_range(gauge, 0, 100);
    lv_arc_set_value(gauge, 0);
    lv_obj_set_clickable(gauge, false);
    chart_toggle = kct_button(parent, "PAUSE", 10, 170, 145, 34, kct_chart_pause);
    chart_toggle_label = lv_obj_get_child(chart_toggle, 0);
    kct_button(parent, "LINE / BAR", 166, 170, 145, 34, kct_chart_type);
    lv_obj_t *spinner = lv_spinner_create(parent);
    lv_obj_set_pos(spinner, 382, 164);
    lv_obj_set_size(spinner, 40, 40);
}

/// @brief Keep the most recent terminal output in a bounded text buffer.
static void kct_terminal_append(const char *text)
{
    const size_t capacity = sizeof(terminal_history);
    size_t used = strlen(terminal_history);
    size_t length = strlen(text);
    if(length >= capacity)
    {
        text += length - capacity + 1u;
        length = capacity - 1u;
    }
    if(used + length >= capacity)
    {
        size_t discard = used + length - capacity + 1u;
        while(discard < used && terminal_history[discard - 1u] != '\n')
            discard++;
        memmove(terminal_history, terminal_history + discard, used - discard + 1u);
        used -= discard;
    }
    memcpy(terminal_history + used, text, length + 1u);
}

static void kct_terminal_run(lv_event_t *event)
{
    (void)event;
    const char *command = lv_textarea_get_text(terminal_input);
    if(!*command)
        return;
    char output[160];
    const kct_guition_terminal_action action =
        kct_guition_terminal_execute(command, ((uint64_t)esp_timer_get_time() - application_start) / 1000000u,
            fps_meter.frames_per_second, touch_count, output, sizeof(output));
    if(action == KCT_TERMINAL_CLEAR)
        terminal_history[0] = '\0';
    else
    {
        kct_terminal_append("> ");
        kct_terminal_append(command);
        kct_terminal_append("\n");
        kct_terminal_append(output);
        kct_terminal_append("\n");
    }
    lv_textarea_set_text(terminal_input, "");
    lv_label_set_text(terminal_output, terminal_history);
    lv_obj_t *log = lv_obj_get_parent(terminal_output);
    lv_obj_update_layout(log);
    lv_obj_scroll_to_y(log, lv_obj_get_height(terminal_output), LV_ANIM_OFF);
    if(action == KCT_TERMINAL_HOME)
        kct_show_page(KCT_DESKTOP);
}

static void kct_create_terminal(lv_obj_t *parent)
{
    lv_obj_t *log = lv_obj_create(parent);
    lv_obj_set_pos(log, 6, 3);
    lv_obj_set_size(log, 468, 64);
    lv_obj_set_style_pad_all(log, 3, 0);
    terminal_output = kct_label(log, terminal_history, 0, 0);
    lv_obj_set_width(terminal_output, 443);
    lv_label_set_long_mode(terminal_output, LV_LABEL_LONG_MODE_WRAP);
    terminal_input = lv_textarea_create(parent);
    lv_textarea_set_one_line(terminal_input, true);
    lv_textarea_set_max_length(terminal_input, 71);
    lv_textarea_set_placeholder_text(terminal_input, "Type HELP");
    lv_obj_set_pos(terminal_input, 6, 70);
    lv_obj_set_size(terminal_input, 375, 34);
    kct_button(parent, "RUN", 388, 70, 86, 34, kct_terminal_run);
    keyboard = lv_keyboard_create(parent);
    lv_obj_set_size(keyboard, 480, 104);
    // The keyboard defaults to bottom-centre alignment. A positive Y offset
    // would place it outside the 212-pixel-high terminal page.
    lv_obj_align(keyboard, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_pad_all(keyboard, 3, LV_PART_MAIN);
    lv_obj_set_style_pad_row(keyboard, 2, LV_PART_MAIN);
    lv_obj_set_style_pad_column(keyboard, 2, LV_PART_MAIN);
    lv_obj_set_style_bg_color(keyboard, lv_color_hex(0x141414), LV_PART_MAIN);
    lv_obj_set_style_bg_color(keyboard, lv_color_hex(0x202020), LV_PART_ITEMS);
    lv_obj_set_style_text_color(keyboard, lv_color_hex(0xffe5a0), LV_PART_ITEMS);
    lv_obj_set_style_border_color(keyboard, kct_gold(), LV_PART_ITEMS);
    lv_obj_set_style_border_width(keyboard, 1, LV_PART_ITEMS);
    lv_keyboard_set_textarea(keyboard, terminal_input);
    // Both Enter on a one-line textarea and the keyboard OK key emit READY.
    // Listen only on the textarea so OK cannot execute the command twice.
    lv_obj_add_event_cb(terminal_input, kct_terminal_run, LV_EVENT_READY, NULL);
}

static void kct_canvas_stroke(lv_event_t *event)
{
    const lv_event_code_t code = lv_event_get_code(event);
    if(code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST)
    {
        drawing = false;
        return;
    }
    lv_point_t point;
    lv_area_t bounds;
    lv_indev_get_point(graphics.lvgl_input, &point);
    lv_obj_get_coords(canvas, &bounds);
    point.x -= bounds.x1;
    point.y -= bounds.y1;
    if(point.x < 0 || point.x >= KCT_CANVAS_WIDTH || point.y < 0 || point.y >= KCT_CANVAS_HEIGHT)
    {
        drawing = false;
        return;
    }
    if(!drawing)
        previous_draw = point;
    const int dx = point.x - previous_draw.x;
    const int dy = point.y - previous_draw.y;
    int steps = abs(dx) > abs(dy) ? abs(dx) : abs(dy);
    if(steps == 0)
        steps = 1;
    for(int step = 0; step <= steps; step++)
    {
        const int x = previous_draw.x + dx * step / steps;
        const int y = previous_draw.y + dy * step / steps;
        for(int offset_y = -2; offset_y <= 2; offset_y++)
        {
            for(int offset_x = -2; offset_x <= 2; offset_x++)
            {
                if(x + offset_x >= 0 && x + offset_x < KCT_CANVAS_WIDTH && y + offset_y >= 0 &&
                    y + offset_y < KCT_CANVAS_HEIGHT)
                {
                    lv_canvas_set_px(canvas, x + offset_x, y + offset_y, lv_color_hex(palette[colour_index]),
                        LV_OPA_COVER);
                }
            }
        }
    }
    previous_draw = point;
    drawing = true;
}

static void kct_canvas_colour(lv_event_t *event)
{
    lv_obj_t *target = lv_event_get_current_target_obj(event);
    for(unsigned int index = 0u; index < 4u; index++)
    {
        if(target == canvas_palette[index])
            colour_index = index;
        lv_obj_set_style_border_width(canvas_palette[index], index == colour_index ? 3 : 1, 0);
    }
}

static void kct_canvas_clear(lv_event_t *event)
{
    (void)event;
    lv_canvas_fill_bg(canvas, lv_color_hex(palette[3]), LV_OPA_COVER);
}

static void kct_create_canvas(lv_obj_t *parent)
{
    canvas = lv_canvas_create(parent);
    lv_canvas_set_buffer(canvas, canvas_buffer, KCT_CANVAS_WIDTH, KCT_CANVAS_HEIGHT, LV_COLOR_FORMAT_RGB565);
    lv_canvas_fill_bg(canvas, lv_color_hex(palette[3]), LV_OPA_COVER);
    lv_obj_set_pos(canvas, 16, 8);
    lv_obj_set_style_border_width(canvas, 1, 0);
    lv_obj_set_style_border_color(canvas, kct_gold(), 0);
    lv_obj_set_clickable(canvas, true);
    lv_obj_set_scrollable(canvas, false);
    lv_obj_add_event_cb(canvas, kct_canvas_stroke, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(canvas, kct_canvas_stroke, LV_EVENT_PRESSING, NULL);
    lv_obj_add_event_cb(canvas, kct_canvas_stroke, LV_EVENT_RELEASED, NULL);
    lv_obj_add_event_cb(canvas, kct_canvas_stroke, LV_EVENT_PRESS_LOST, NULL);
    const char *names[] = {"GOLD", "PALE", "WHITE", "ERASE"};
    for(unsigned int index = 0u; index < 4u; index++)
    {
        canvas_palette[index] = kct_button(parent, names[index], 8 + (int)index * 91, 164, 85, 36, kct_canvas_colour);
    }
    lv_obj_set_style_border_width(canvas_palette[0], 3, 0);
    kct_button(parent, "CLEAR", 380, 164, 92, 36, kct_canvas_clear);
}

static void kct_reset_touches(lv_event_t *event)
{
    (void)event;
    touch_count = 0u;
}

static void kct_create_system(lv_obj_t *parent)
{
    kct_label(parent, "GUITION JC4827W543C / ESP32-S3", 12, 12);
    kct_label(parent, "NV3041A QSPI / GT911 / LVGL 9", 12, 39);
    kct_label(parent, "FPS TIMER: GPTIMER / 1 MHz", 12, 66);
    system_label = kct_label(parent, "Uptime: 0 s", 12, 96);
    touch_label = kct_label(parent, "Touch: 0, 0 / 0", 12, 124);
    kct_button(parent, "RESET TOUCH COUNT", 12, 164, 250, 36, kct_reset_touches);
}

/// @brief Build persistent LVGL pages; switching preserves widget state.
static void kct_create_desktop(void)
{
    lv_theme_t *theme =
        lv_theme_default_init(graphics.lvgl_display, kct_gold(), lv_color_hex(0xb88a27), true, LV_FONT_DEFAULT);
    lv_display_set_theme(graphics.lvgl_display, theme);
    lv_obj_t *screen = lv_screen_active();
    lv_obj_set_style_bg_color(screen, lv_color_hex(0x050505), 0);
    lv_obj_set_style_text_color(screen, lv_color_hex(0xffe5a0), 0);
    lv_obj_set_style_pad_all(screen, 0, 0);
    lv_obj_set_scrollable(screen, false);
    home_button = kct_button(screen, "HOME", 4, 3, 72, 29, kct_navigation);
    title_label = kct_label(screen, "DESKTOP", 90, 10);
    fps_label = kct_label(screen, "FPS: --", 365, 10);
    for(unsigned int index = 0u; index < KCT_PAGE_COUNT; index++)
    {
        pages[index] = lv_obj_create(screen);
        lv_obj_remove_style_all(pages[index]);
        lv_obj_set_pos(pages[index], 0, 35);
        lv_obj_set_size(pages[index], 480, 212);
        lv_obj_set_style_bg_color(pages[index], lv_color_hex(0x080808), 0);
        lv_obj_set_style_bg_opa(pages[index], LV_OPA_COVER, 0);
        lv_obj_set_scrollable(pages[index], false);
        lv_obj_set_hidden(pages[index], index != KCT_DESKTOP);
    }
    kct_create_launcher(pages[KCT_DESKTOP]);
    kct_create_controls(pages[KCT_CONTROLS]);
    kct_create_lists(pages[KCT_LISTS]);
    kct_create_charts(pages[KCT_CHARTS]);
    kct_create_terminal(pages[KCT_TERMINAL]);
    kct_create_canvas(pages[KCT_CANVAS]);
    kct_create_system(pages[KCT_SYSTEM]);
    kct_label(screen, "KCT DESKTOP / LVGL 9", 8, 252);
    kct_label(screen, "JC4827W543C", 355, 252);
}

/// @brief Animate visible instrumentation from hardware-backed ESP Timer time.
static void kct_animate(lv_timer_t *timer)
{
    (void)timer;
    const uint32_t now_ms = (uint32_t)((uint64_t)esp_timer_get_time() / 1000u);
    if(current_page == KCT_DESKTOP)
    {
        const int points[16][2] =
            {{0, -30}, {12, -28}, {21, -21}, {28, -12}, {30, 0}, {28, 12}, {21, 21}, {12, 28}, {0, 30}, {-12, 28},
                {-21, 21}, {-28, 12}, {-30, 0}, {-28, -12}, {-21, -21}, {-12, -28}};
        const unsigned int index = (now_ms / 16u) % 64u;
        if(index != last_orbit_index)
        {
            const unsigned int start = index / 4u;
            const unsigned int end = (start + 1u) % 16u;
            const int part = (int)(index % 4u);
            lv_obj_set_pos(orbit_dot, 237 + (points[start][0] * (4 - part) + points[end][0] * part) / 4,
                103 + (points[start][1] * (4 - part) + points[end][1] * part) / 4);
            last_orbit_index = index;
        }
    }
    if(current_page == KCT_CHARTS && chart_running && now_ms - chart_last_ms >= 100u)
    {
        chart_last_ms = now_ms;
        const int value = (int)((chart_sample++ * 19u) % 101u);
        lv_chart_set_next_value(chart, series, value);
        lv_arc_set_value(gauge, value);
    }
    if(current_page == KCT_SYSTEM && now_ms - system_last_ms >= 200u)
    {
        system_last_ms = now_ms;
        lv_label_set_text_fmt(system_label, "Uptime: %" PRIu64 " s",
            ((uint64_t)esp_timer_get_time() - application_start) / 1000000u);
        lv_label_set_text_fmt(touch_label, "Touch: %d, %d / %" PRIu32, (int)touch_point.x, (int)touch_point.y,
            touch_count);
    }
}

#if KCT_DESKTOP_TOUCH_IRQ
static void kct_touch_irq(void *arg)
{
    if(kct_lvgl_system_event_signal_from_isr(arg))
        portYIELD_FROM_ISR();
}

static void kct_touch_irq_stop(void)
{
    if(touch_service_owned)
        (void)gpio_intr_disable(session.touch_display.gt911_interrupt_gpio_number);
    if(touch_handler_added)
    {
        (void)gpio_isr_handler_remove(session.touch_display.gt911_interrupt_gpio_number);
        touch_handler_added = false;
    }
    if(touch_service_owned)
    {
        gpio_uninstall_isr_service();
        touch_service_owned = false;
    }
    kct_lvgl_system_event_deinitialize(&touch_wake);
    touch_irq_active = false;
}

static esp_err_t kct_touch_irq_start(void)
{
    const gpio_num_t pin = session.touch_display.gt911_interrupt_gpio_number;
    if(pin == GPIO_NUM_NC)
        return ESP_ERR_NOT_SUPPORTED;
    esp_err_t result = kct_lvgl_system_event_initialize(&touch_wake);
    // Do not take over a GPIO ISR service installed by another component.
    if(result == ESP_OK)
    {
        result = gpio_install_isr_service(0);
        touch_service_owned = result == ESP_OK;
    }
    if(result == ESP_OK)
        result = gpio_set_intr_type(pin, GPIO_INTR_ANYEDGE);
    if(result == ESP_OK)
    {
        result = gpio_isr_handler_add(pin, kct_touch_irq, &touch_wake);
        touch_handler_added = result == ESP_OK;
    }
    if(result == ESP_OK)
        result = gpio_intr_enable(pin);
    if(result == ESP_OK)
        touch_irq_active = true;
    else
        kct_touch_irq_stop();
    return result;
}
#endif

/// @brief Commit only rendered refreshes whose final transfer succeeded.
static esp_err_t kct_run(kct_timer *timer)
{
    for(;;)
    {
        uint64_t before = 0u, after = 0u;
        esp_err_t result = kct_fps_now(&before);
        if(result != ESP_OK)
            return result;
        kct_lvgl_system_fps_meter_begin(&fps_meter, (int64_t)before);
        uint32_t delay_ms = 1u;
        result = kct_lvgl_system_process_with_extended_delay(&graphics, &delay_ms);
        if(result != ESP_OK)
            return result;
        result = kct_lvgl_system_complete_flush(&graphics);
        if(result != ESP_OK)
            return result;
        result = kct_fps_now(&after);
        if(result != ESP_OK)
            return result;
        if(kct_lvgl_system_fps_meter_finish(&fps_meter, (int64_t)after))
        {
            lv_label_set_text_fmt(fps_label, "FPS: %" PRIu32, fps_meter.frames_per_second);
            printf("FPS: %" PRIu32 "\n", fps_meter.frames_per_second);
        }
        // LVGL retains its touch polling cap.
#if KCT_DESKTOP_TOUCH_IRQ
        if(touch_irq_active)
        {
            bool signalled = false;
            result = kct_lvgl_system_event_wait_signal(&touch_wake, delay_ms, &signalled);
            // Read in task context; LVGL's ordinary input timer remains the fallback.
            if(result == ESP_OK && signalled)
                lv_indev_read(graphics.lvgl_input);
        }
        else
#endif
        {
            const uint64_t deadline = kct_timer_now() + (uint64_t)delay_ms * 1000u;
            result = kct_timer_wait_until(timer, deadline);
        }
        if(result != ESP_OK)
            return result;
    }
}

/// @brief Run the desktop using a device session that outlives LVGL.
void app_main(void)
{
    application_start = (uint64_t)esp_timer_get_time();
    esp_err_t result = kct_guition_validate_profile();
    kct_timer *timer = NULL;
    lv_timer_t *animation_timer = NULL;
    if(result == ESP_OK)
    {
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
        printf("Before LVGL: internal free: %zu; PSRAM free: %zu\n",
            heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
            heap_caps_get_free_size(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
        result = kct_lvgl_system_initialize_touch_display(&graphics, &session.touch_display);
        if(result == ESP_OK)
        {
            printf("LVGL draw buffer: %zu bytes in %s\n", graphics.draw_buffer_bytes,
                esp_ptr_external_ram(graphics.draw_buffer) ? "PSRAM" : "internal RAM");
        }
    }
    if(result == ESP_OK)
        result = kct_fps_timer_start();
    if(result == ESP_OK)
        result = kct_timer_create(&timer, KCT_TIMER_ESP);
    if(result == ESP_OK)
    {
        canvas_buffer = heap_caps_aligned_alloc(64u, (size_t)KCT_CANVAS_WIDTH * KCT_CANVAS_HEIGHT * 2u,
            MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if(canvas_buffer == NULL)
            result = ESP_ERR_NO_MEM;
    }
    if(result == ESP_OK)
    {
        lv_indev_set_read_cb(graphics.lvgl_input, kct_read_touch);
        lv_display_add_event_cb(graphics.lvgl_display, kct_refresh_event, LV_EVENT_REFR_START, NULL);
        lv_display_add_event_cb(graphics.lvgl_display, kct_refresh_event, LV_EVENT_RENDER_START, NULL);
        lv_display_add_event_cb(graphics.lvgl_display, kct_refresh_event, LV_EVENT_REFR_READY, NULL);
        kct_create_desktop();
        printf("Desktop ready: internal free: %zu; DMA largest block: %zu; PSRAM free: %zu\n",
            heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
            heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA),
            heap_caps_get_free_size(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
#if KCT_DESKTOP_TOUCH_IRQ
        const esp_err_t irq_result = kct_touch_irq_start();
        printf("Touch IRQ: %s; periodic input polling remains enabled.\n", esp_err_to_name(irq_result));
#endif
        animation_timer = lv_timer_create(kct_animate, 16u, NULL);
        if(animation_timer == NULL)
            result = ESP_ERR_NO_MEM;
        else
        {
            printf("Guition LVGL desktop: %s FPS measurement active.\n",
                KCT_DESKTOP_GPTIMER_FPS ? "GPTimer 1 MHz" : "ESP Timer");
            result = kct_run(timer);
        }
    }
    fprintf(stderr, "Desktop stopped: %s\n", esp_err_to_name(result));
#if KCT_DESKTOP_TOUCH_IRQ
    kct_touch_irq_stop();
#endif
    if(animation_timer != NULL)
        lv_timer_delete(animation_timer);
    const esp_err_t cleanup = kct_timer_delete(&timer);
    if(cleanup != ESP_OK)
        fprintf(stderr, "Timer cleanup failed: %s\n", esp_err_to_name(cleanup));
#if KCT_DESKTOP_GPTIMER_FPS
    if(timer_running)
        (void)gptimer_stop(fps_timer);
    if(timer_enabled)
        (void)gptimer_disable(fps_timer);
    if(fps_timer != NULL)
        (void)gptimer_del_timer(fps_timer);
#endif
    // LVGL borrows the session's controller and canvas. Release LVGL first.
    if(graphics.initialized)
    {
        const esp_err_t graphics_cleanup = kct_lvgl_system_deinitialize(&graphics);
        if(graphics_cleanup != ESP_OK)
        {
            fprintf(stderr, "LVGL cleanup failed: %s\n", esp_err_to_name(graphics_cleanup));
            return;
        }
    }
    if(canvas_buffer != NULL)
    {
        heap_caps_free(canvas_buffer);
        canvas_buffer = NULL;
    }
    // Also release resources left by an unsuccessful session startup.
    const esp_err_t session_cleanup = kct_device_session_deinitialize(&session);
    if(session_cleanup != ESP_OK)
    {
        fprintf(stderr, "Device session cleanup failed: %s\n", esp_err_to_name(session_cleanup));
    }
}

// End of file.
