///
/// @file kct_guition_rocket_test.c
///
/// @brief LVGL rocket simulation and touch controls for the Guition JC4827W543C.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "driver/i2c_master.h"
#include "esp_err.h"

#include "kct_device_configuration.h"
#include "kct_device_session.h"
#include "kct_lvgl_system.h"
#include "kct_timers.h"
#include "kct_guition_rocket_art.h"
#include "kct_guition_rocket_simulation.h"

static kct_device_session session = {0};
static kct_lvgl_system graphics = {0};
static kct_guition_rocket_simulation simulation = {0};
static lv_point_t touch_point = {0};
static bool touch_pressed;
static lv_obj_t *sky;
static lv_obj_t *ground;
static lv_obj_t *gantry;
static lv_obj_t *rocket;
static lv_obj_t *boosters[2];
static lv_obj_t *plumes[3];
static lv_obj_t *plume_cores[3];
static lv_obj_t *stars[8];
static lv_obj_t *status_label;
static lv_obj_t *time_label;
static lv_obj_t *scene_label;
static lv_obj_t *altitude_label;
static lv_obj_t *velocity_label;
static lv_obj_t *acceleration_label;
static lv_obj_t *thrust_label;
static lv_obj_t *pressure_label;
static lv_obj_t *apogee_label;
static lv_obj_t *mass_label;
static lv_obj_t *main_label;
static lv_obj_t *boost_label;
static lv_obj_t *main_bar;
static lv_obj_t *boost_bar;
static lv_obj_t *buttons[4];
static lv_obj_t *button_labels[4];
static kct_guition_rocket_command commands[] =
{
    KCT_ROCKET_FUEL, KCT_ROCKET_FIRE, KCT_ROCKET_BOOST, KCT_ROCKET_RESET
};

/// @brief Verify the compiled board profile before initialising hardware.
static esp_err_t kct_guition_validate_profile(void)
{
    const char *expected_device_id = "guition_jc4827w543c";
    const kct_device_configuration_identity display_identity = kct_device_configuration_get_display_identity();
    const kct_device_configuration_identity mcu_identity = kct_device_configuration_get_mcu_board_identity();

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
        configuration.panel_width_pixels != KCT_ROCKET_WIDTH ||
        configuration.panel_height_pixels != KCT_ROCKET_HEIGHT ||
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
        touch_configuration.i2c_address != 0x5du || touch_configuration.screen_width_pixels != KCT_ROCKET_WIDTH ||
        touch_configuration.screen_height_pixels != KCT_ROCKET_HEIGHT)
    {
        return ESP_ERR_INVALID_STATE;
    }

    return ESP_OK;
}

/// @brief Preserve the last touch state until the GT911 supplies a fresh report.
static void kct_guition_rocket_read_touch(lv_indev_t *input, lv_indev_data_t *data)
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

    if(result != ESP_OK && graphics.last_error == ESP_OK)
    {
        graphics.last_error = result;
    }

    data->point = touch_point;
    data->state = touch_pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

static void kct_guition_rocket_colour(lv_obj_t *object, uint32_t colour)
{
    lv_obj_set_style_bg_color(object, lv_color_hex(colour), 0);
    lv_obj_set_style_bg_opa(object, LV_OPA_COVER, 0);
}

static void kct_guition_rocket_visible(lv_obj_t *object, bool visible)
{
    if(lv_obj_is_hidden(object) == visible)
    {
        lv_obj_set_hidden(object, !visible);
    }
}

/// @brief Create a non-scrolling LVGL surface with absolute local coordinates.
static lv_obj_t *kct_guition_rocket_panel(lv_obj_t *parent, int x, int y, int width, int height, uint32_t colour,
    int radius, bool clickable)
{
    lv_obj_t *object = clickable ? lv_button_create(parent) : lv_obj_create(parent);
    if(object != NULL)
    {
        lv_obj_remove_style_all(object);
        lv_obj_set_scrollable(object, false);
        lv_obj_set_clickable(object, clickable);
        lv_obj_set_style_pad_all(object, 0, 0);
        lv_obj_set_pos(object, x, y);
        lv_obj_set_size(object, width, height);
        kct_guition_rocket_colour(object, colour);
        lv_obj_set_style_radius(object, radius, 0);
    }

    return object;
}

static lv_obj_t *kct_guition_rocket_label(lv_obj_t *parent, int x, int y, const char *text, uint32_t colour)
{
    lv_obj_t *object = lv_label_create(parent);
    if(object != NULL)
    {
        lv_obj_set_clickable(object, false);
        lv_obj_set_style_text_font(object, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(object, lv_color_hex(colour), 0);
        lv_obj_set_pos(object, x, y);
        lv_label_set_text(object, text);
    }

    return object;
}

static void kct_guition_rocket_text(lv_obj_t *object, const char *text)
{
    if(strcmp(lv_label_get_text(object), text) != 0)
    {
        lv_label_set_text(object, text);
    }
}

static lv_obj_t *kct_guition_rocket_image(lv_obj_t *parent, const lv_image_dsc_t *source, int x, int y)
{
    lv_obj_t *object = lv_image_create(parent);
    if(object != NULL)
    {
        lv_obj_set_clickable(object, false);
        lv_obj_set_pos(object, x, y);
        lv_image_set_src(object, source);
    }

    return object;
}

static lv_obj_t *kct_guition_rocket_bar(lv_obj_t *parent, int y, uint32_t colour)
{
    lv_obj_t *object = lv_bar_create(parent);
    if(object != NULL)
    {
        lv_obj_remove_style_all(object);
        lv_obj_set_clickable(object, false);
        lv_obj_set_pos(object, 8, y);
        lv_obj_set_size(object, 266, 8);
        kct_guition_rocket_colour(object, 0x263b50u);
        lv_obj_set_style_radius(object, 4, 0);
        lv_obj_set_style_bg_color(object, lv_color_hex(colour), LV_PART_INDICATOR);
        lv_obj_set_style_bg_opa(object, LV_OPA_COVER, LV_PART_INDICATOR);
        lv_obj_set_style_radius(object, 4, LV_PART_INDICATOR);
        lv_bar_set_range(object, 0, 100);
    }

    return object;
}

/// @brief Draw the fictional vehicle and telemetry from the current model state.
static void kct_guition_rocket_update_screen(void)
{
    static const char *const phases[] =
    {
        "EMPTY", "FUELING", "READY", "COUNTDOWN", "POWERED", "COAST", "DESCENT", "IMPACT"
    };

    char text[64];
    if(simulation.phase == KCT_ROCKET_COUNTDOWN)
    {
        snprintf(text, sizeof(text), "T-%.1f s", simulation.countdown_seconds);
    }
    else
    {
        snprintf(text, sizeof(text), "%s", phases[simulation.phase]);
    }

    kct_guition_rocket_text(status_label, text);
    snprintf(text, sizeof(text), "MET %05.1f s", simulation.mission_seconds);
    kct_guition_rocket_text(time_label, text);
    snprintf(text, sizeof(text), "%.2f km", simulation.altitude_m / 1000.0);
    kct_guition_rocket_text(altitude_label, text);
    snprintf(text, sizeof(text), "%+.0f m/s", simulation.velocity_mps);
    kct_guition_rocket_text(velocity_label, text);
    snprintf(text, sizeof(text), "%+.1f m/s2", simulation.acceleration_mps2);
    kct_guition_rocket_text(acceleration_label, text);
    snprintf(text, sizeof(text), "%.0f kN", simulation.thrust_n / 1000.0);
    kct_guition_rocket_text(thrust_label, text);
    snprintf(text, sizeof(text), "%.0f / %.0f kPa", simulation.dynamic_pressure_pa / 1000.0,
        simulation.maximum_dynamic_pressure_pa / 1000.0);
    kct_guition_rocket_text(pressure_label, text);
    snprintf(text, sizeof(text), "%.2f km", simulation.maximum_altitude_m / 1000.0);
    kct_guition_rocket_text(apogee_label, text);
    snprintf(text, sizeof(text), "MASS %.1f t  |  T/W %.2f", simulation.mass_kg / 1000.0,
        simulation.thrust_n / (simulation.mass_kg * kct_guition_rocket_gravity(simulation.altitude_m)));
    kct_guition_rocket_text(mass_label, text);

    const unsigned int main_percent = kct_guition_rocket_main_percent(&simulation);
    const unsigned int boost_percent = kct_guition_rocket_boost_percent(&simulation);
    snprintf(text, sizeof(text), "MAIN %u%%  %.1f t", main_percent, simulation.main_propellant_kg / 1000.0);
    kct_guition_rocket_text(main_label, text);
    snprintf(text, sizeof(text), "BOOST %u%%  %s", boost_percent,
        simulation.boost_separated  ? "SEPARATED" :
            simulation.boost_active ? "FIRING" :
            simulation.boost_armed  ? "ARMED" :
                                      "STANDBY");
    kct_guition_rocket_text(boost_label, text);
    lv_bar_set_value(main_bar, (int32_t)main_percent, LV_ANIM_OFF);
    lv_bar_set_value(boost_bar, (int32_t)boost_percent, LV_ANIM_OFF);

    const double altitude = simulation.altitude_m;
    const uint32_t sky_colour = altitude < 2000.0 ? 0x42769au :
        altitude < 15000.0                        ? 0x26496bu :
        altitude < 35000.0                        ? 0x172c4bu :
                                                    0x08152du;
    static uint32_t previous_sky_colour = 0u;
    if(previous_sky_colour != sky_colour)
    {
        kct_guition_rocket_colour(sky, sky_colour);
        previous_sky_colour = sky_colour;
    }

    for(size_t index = 0u; index < sizeof(stars) / sizeof(stars[0]); index++)
    {
        kct_guition_rocket_visible(stars[index], altitude >= 35000.0);
    }

    const int ground_offset = (int)fmin(153.0, altitude / 15.0);
    lv_obj_set_y(ground, 158 + ground_offset);
    lv_obj_set_y(gantry, 53 + ground_offset);
    const int rocket_y = 25 - (int)fmin(9.0, altitude / 70.0);
    lv_obj_set_y(rocket, rocket_y);
    const bool impacted = simulation.phase == KCT_ROCKET_IMPACT;
    const double separation_age =
        simulation.boost_separated ? simulation.mission_seconds - simulation.boost_separation_seconds : 0.0;
    const bool separating = simulation.boost_separated && separation_age < 6.0;
    const int separation_x = (int)fmin(60.0, separation_age * 10.0);
    const int separation_y = (int)fmin(80.0, separation_age * 13.0);
    kct_guition_rocket_visible(rocket, !impacted);

    for(size_t index = 0u; index < 2u; index++)
    {
        const int x = index == 0u ? 44 - separation_x : 113 + separation_x;
        lv_obj_set_pos(boosters[index], x, rocket_y + 37 + separation_y);
        kct_guition_rocket_visible(boosters[index], (!simulation.boost_separated || separating) && !impacted);
    }

    const double thrusts[] = {simulation.main_thrust_n, simulation.boost_thrust_n, simulation.boost_thrust_n};
    const int flame_widths[] = {24, 15, 15};
    const int flicker = (int)((simulation.last_microseconds / 50000u) % 5u);

    for(size_t index = 0u; index < 3u; index++)
    {
        const bool burning = thrusts[index] > 0.0 && !impacted;
        kct_guition_rocket_visible(plumes[index], burning);
        kct_guition_rocket_visible(plume_cores[index], burning);
        if(burning)
        {
            lv_obj_set_y(plumes[index], rocket_y + 122);
            lv_obj_set_y(plume_cores[index], rocket_y + 122);
            lv_obj_set_size(plumes[index], flame_widths[index], 23 + flicker);
            lv_obj_set_size(plume_cores[index], flame_widths[index] / 2, 13 + flicker);
        }
    }

    kct_guition_rocket_text(scene_label,
        impacted                                   ? "GROUND IMPACT" :
            simulation.phase == KCT_ROCKET_FUELING ? "PROPELLANT LOAD" :
            separating                             ? "BOOST SEPARATION" :
            altitude >= 100000.0                   ? "100 km + | IN SPACE" :
                                                     "VERTICAL FLIGHT");

    const bool can_fuel = simulation.phase == KCT_ROCKET_EMPTY;
    const bool can_fire = simulation.phase == KCT_ROCKET_READY || simulation.phase == KCT_ROCKET_COUNTDOWN;
    const bool can_boost = can_fire ||
        (simulation.phase == KCT_ROCKET_POWERED && !simulation.boost_active && !simulation.boost_separated &&
            simulation.boost_propellant_kg > 0.0);
    const uint32_t colours[] =
    {
        can_fuel ? 0x146c77u : 0x24374au, can_fire ? 0xa34a37u : 0x24374au, can_boost ? 0x9a641du : 0x24374au, 0x35516du
    };
    const char *const captions[] =
        {"FUEL", simulation.phase == KCT_ROCKET_COUNTDOWN ? "CANCEL" : "FIRE",
            simulation.boost_separated  ? "SEP" :
                simulation.boost_active ? "BOOST ON" :
                simulation.boost_armed  ? "DISARM" :
                                          "BOOST",
            "RESET"};

    for(size_t index = 0u; index < 4u; index++)
    {
        static uint32_t previous_colours[4] = {0};
        if(previous_colours[index] != colours[index])
        {
            kct_guition_rocket_colour(buttons[index], colours[index]);
            previous_colours[index] = colours[index];
        }

        kct_guition_rocket_text(button_labels[index], captions[index]);
    }
}

/// @brief Handle one completed touch gesture, never a repeated held press.
static void kct_guition_rocket_control(lv_event_t *event)
{
    const kct_guition_rocket_command *command = lv_event_get_user_data(event);
    kct_guition_rocket_simulation_advance(&simulation, kct_timer_now());
    if(command != NULL)
    {
        (void)kct_guition_rocket_simulation_command(&simulation, *command);
    }

    kct_guition_rocket_update_screen();
}

static esp_err_t kct_guition_rocket_create_screen(void)
{
    lv_obj_t *screen = lv_display_get_screen_active(graphics.lvgl_display);
    if(screen == NULL)
    {
        return ESP_ERR_INVALID_STATE;
    }

    lv_obj_remove_style_all(screen);
    lv_obj_set_scrollable(screen, false);
    lv_obj_set_style_pad_all(screen, 0, 0);
    kct_guition_rocket_colour(screen, 0x101e2eu);

    lv_obj_t *header = kct_guition_rocket_panel(screen, 0, 0, 480, 29, 0x20374cu, 0, false);
    sky = kct_guition_rocket_panel(screen, 5, 33, 180, 193, 0x42769au, 5, false);
    lv_obj_t *telemetry = kct_guition_rocket_panel(screen, 190, 33, 285, 193, 0x182d40u, 5, false);
    if(header == NULL || sky == NULL || telemetry == NULL)
    {
        return ESP_ERR_NO_MEM;
    }

    status_label = kct_guition_rocket_label(header, 152, 7, "EMPTY", 0xffd18cu);
    time_label = kct_guition_rocket_label(header, 345, 7, "MET 000.0 s", 0xc7e0f3u);
    if(kct_guition_rocket_label(header, 8, 7, "KCT ROCKET LAB", 0x80dce8u) == NULL ||
        kct_guition_rocket_label(header, 277, 7, "8x SIM", 0x8faec7u) == NULL || status_label == NULL ||
        time_label == NULL)
    {
        return ESP_ERR_NO_MEM;
    }

    const int star_positions[][2] =
        {{12, 13}, {38, 32}, {157, 17}, {145, 61}, {25, 82}, {170, 95}, {8, 122}, {156, 144}};
    for(size_t index = 0u; index < sizeof(stars) / sizeof(stars[0]); index++)
    {
        stars[index] = kct_guition_rocket_panel(sky, star_positions[index][0], star_positions[index][1], 2, 2,
            0xd9ebffu, 1, false);
        if(stars[index] == NULL)
        {
            return ESP_ERR_NO_MEM;
        }
    }

    ground = kct_guition_rocket_panel(sky, 0, 158, 180, 40, 0x293d45u, 0, false);
    if(ground == NULL || kct_guition_rocket_panel(ground, 33, 0, 114, 8, 0x9aadb6u, 0, false) == NULL ||
        kct_guition_rocket_panel(ground, 49, 8, 82, 7, 0x4d6575u, 0, false) == NULL)
    {
        return ESP_ERR_NO_MEM;
    }

    gantry = kct_guition_rocket_panel(sky, 11, 53, 20, 105, 0x536a7bu, 0, false);
    if(gantry == NULL || kct_guition_rocket_panel(gantry, 3, 0, 3, 105, 0xc0d0d9u, 0, false) == NULL ||
        kct_guition_rocket_panel(gantry, 14, 0, 3, 105, 0xa2b7c7u, 0, false) == NULL)
    {
        return ESP_ERR_NO_MEM;
    }

    for(int y = 4; y < 100; y += 12)
    {
        if(kct_guition_rocket_panel(gantry, 3, y, 14, 2, 0xd6e1e9u, 0, false) == NULL)
        {
            return ESP_ERR_NO_MEM;
        }
    }

    const int flame_x[] = {78, 48, 117};
    const int flame_width[] = {24, 15, 15};
    for(size_t index = 0u; index < 3u; index++)
    {
        plumes[index] = kct_guition_rocket_panel(sky, flame_x[index], 147, flame_width[index], 26, 0xf07830u, 8, false);
        plume_cores[index] = kct_guition_rocket_panel(sky, flame_x[index] + flame_width[index] / 4, 147,
            flame_width[index] / 2, 16, 0xffe5a0u, 5, false);
        if(plumes[index] == NULL || plume_cores[index] == NULL)
        {
            return ESP_ERR_NO_MEM;
        }
    }

    boosters[0] = kct_guition_rocket_image(sky, &kct_guition_rocket_booster, 44, 62);
    boosters[1] = kct_guition_rocket_image(sky, &kct_guition_rocket_booster, 113, 62);
    rocket = kct_guition_rocket_image(sky, &kct_guition_rocket_body, 64, 25);
    lv_obj_t *scene_footer = kct_guition_rocket_panel(sky, 0, 174, 180, 19, 0x20374cu, 0, false);
    if(boosters[0] == NULL || boosters[1] == NULL || rocket == NULL || scene_footer == NULL)
    {
        return ESP_ERR_NO_MEM;
    }

    scene_label = kct_guition_rocket_label(scene_footer, 5, 2, "VERTICAL FLIGHT", 0xe4f0fau);
    if(scene_label == NULL)
    {
        return ESP_ERR_NO_MEM;
    }

    // Headings, live values and tank status are separate LVGL labels.
    const char *const metric_titles[] =
        {"ALTITUDE", "VELOCITY", "ACCELERATION", "THRUST", "Q / PEAK Q", "PEAK ALTITUDE"};
    lv_obj_t **metric_values[] =
        {&altitude_label, &velocity_label, &acceleration_label, &thrust_label, &pressure_label, &apogee_label};
    for(size_t index = 0u; index < 6u; index++)
    {
        const int x = index % 2u == 0u ? 8 : 147;
        const int y = 4 + (int)(index / 2u) * 37;
        if(kct_guition_rocket_label(telemetry, x, y, metric_titles[index], 0x8faec7u) == NULL)
        {
            return ESP_ERR_NO_MEM;
        }

        *metric_values[index] = kct_guition_rocket_label(telemetry, x, y + 16, "--", 0xe8f5ffu);
        if(*metric_values[index] == NULL)
        {
            return ESP_ERR_NO_MEM;
        }
    }

    mass_label = kct_guition_rocket_label(telemetry, 8, 116, "MASS", 0xd6e5f2u);
    main_label = kct_guition_rocket_label(telemetry, 8, 137, "MAIN", 0x82dce7u);
    main_bar = kct_guition_rocket_bar(telemetry, 153, 0x34b6c6u);
    boost_label = kct_guition_rocket_label(telemetry, 8, 166, "BOOST", 0xffcf82u);
    boost_bar = kct_guition_rocket_bar(telemetry, 182, 0xf3a84cu);
    if(mass_label == NULL || main_label == NULL || main_bar == NULL || boost_label == NULL || boost_bar == NULL)
    {
        return ESP_ERR_NO_MEM;
    }

    for(size_t index = 0u; index < 4u; index++)
    {
        buttons[index] = kct_guition_rocket_panel(screen, 5 + (int)index * 119, 232, 113, 34, 0x35516du, 5, true);
        if(buttons[index] == NULL)
        {
            return ESP_ERR_NO_MEM;
        }

        button_labels[index] = kct_guition_rocket_label(buttons[index], 0, 0, "", 0xffffffu);
        if(button_labels[index] == NULL)
        {
            return ESP_ERR_NO_MEM;
        }

        lv_obj_center(button_labels[index]);
        lv_obj_add_event_cb(buttons[index], kct_guition_rocket_control, LV_EVENT_CLICKED, &commands[index]);
    }

    kct_guition_rocket_update_screen();

    return ESP_OK;
}

/// @brief Integrate physics independently of the LVGL drawing frequency.
static void kct_guition_rocket_animate(lv_timer_t *timer)
{
    (void)timer;
    kct_guition_rocket_simulation_advance(&simulation, kct_timer_now());
    kct_guition_rocket_update_screen();
}

static esp_err_t kct_guition_rocket_run(kct_timer *timer)
{
    for(;;)
    {
        uint32_t delay = 1u;
        esp_err_t result = kct_lvgl_system_process_with_extended_delay(&graphics, &delay);
        if(result != ESP_OK)
        {
            return result;
        }

        result = kct_lvgl_system_complete_flush(&graphics);
        if(result != ESP_OK)
        {
            return result;
        }

        result = kct_timer_wait_until(timer, kct_timer_now() + (uint64_t)delay * 1000u);
        if(result != ESP_OK)
        {
            return result;
        }
    }
}

/// @brief Own the KCT device session and LVGL lifecycle in one application task.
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
    {
        result = kct_timer_create(&timer, KCT_TIMER_ESP);
    }

    if(result == ESP_OK)
    {
        kct_guition_rocket_simulation_initialize(&simulation, kct_timer_now());
        lv_indev_set_read_cb(graphics.lvgl_input, kct_guition_rocket_read_touch);
        result = kct_guition_rocket_create_screen();
    }

    if(result == ESP_OK)
    {
        animation = lv_timer_create(kct_guition_rocket_animate, 50u, NULL);
        if(animation == NULL)
        {
            result = ESP_ERR_NO_MEM;
        }
    }

    if(result == ESP_OK)
    {
        puts("KCT Rocket Lab: FUEL, optional BOOST, FIRE. Vertical simulation at 8x time.");
        result = kct_guition_rocket_run(timer);
    }

    fprintf(stderr, "Rocket simulation stopped: %s\n", esp_err_to_name(result));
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
