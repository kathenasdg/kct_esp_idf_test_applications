///
/// @file kct_guition_wireless_test.c
///
/// @brief LVGL wireless discovery dashboard and touch controls for the Guition JC4827W543C.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <stdio.h>
#include <string.h>

#include "driver/i2c_master.h"
#include "esp_err.h"

#include "kct_device_configuration.h"
#include "kct_device_session.h"
#include "kct_lvgl_system.h"
#include "kct_timers.h"
#include "kct_guition_wireless_radio.h"

static kct_device_session session = {0};
static kct_lvgl_system graphics = {0};
static lv_point_t touch_point = {0};
static bool touch_pressed;
/// @brief Verify the compiled board profile before initialising hardware.
static esp_err_t kct_guition_validate_profile(void)
{
    const char *expected_device_id = "guition_jc4827w543c";
    const kct_device_configuration_identity display_identity =
        kct_device_configuration_get_display_identity();
    const kct_device_configuration_identity mcu_identity =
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
        configuration.panel_width_pixels != 480u ||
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
        touch_configuration.i2c_address != 0x5du ||
        touch_configuration.screen_width_pixels != 480u ||
        touch_configuration.screen_height_pixels != 272u)
    {
        return ESP_ERR_INVALID_STATE;
    }

    return ESP_OK;
}

/// @brief Preserve the last touch state until the GT911 supplies a fresh report.
static void kct_guition_wireless_read_touch(lv_indev_t *input, lv_indev_data_t *data)
{
    (void)input;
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

    if(result != ESP_OK && graphics.last_error == ESP_OK)
    {
        graphics.last_error = result;
    }

    data->point = touch_point;
    data->state = touch_pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

static void kct_guition_wireless_colour(lv_obj_t *object, uint32_t colour)
{
    lv_obj_set_style_bg_color(object, lv_color_hex(colour), 0);
    lv_obj_set_style_bg_opa(object, LV_OPA_COVER, 0);
}

static void kct_guition_wireless_visible(lv_obj_t *object, bool visible)
{
    if(lv_obj_is_hidden(object) == visible)
    {
        lv_obj_set_hidden(object, !visible);
    }
}

/// @brief Create a non-scrolling LVGL surface with absolute local coordinates.
static lv_obj_t *kct_guition_wireless_panel(lv_obj_t *parent, int x, int y, int width, int height,
    uint32_t colour, int radius, bool clickable)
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
        kct_guition_wireless_colour(object, colour);
        lv_obj_set_style_radius(object, radius, 0);
    }

    return object;
}

static lv_obj_t *kct_guition_wireless_label(lv_obj_t *parent, int x, int y, const char *text,
    uint32_t colour)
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

static void kct_guition_wireless_text(lv_obj_t *object, const char *text)
{
    if(strcmp(lv_label_get_text(object), text) != 0)
    {
        lv_label_set_text(object, text);
    }
}

static const uint32_t accents[] = {0x37d7e5u, 0xffb762u, 0xa99af9u, 0x97a8bcu, 0x6ee7aeu};
static const char *const names[] = {"Wi-Fi", "ESP-NOW", "BLE", "Classic", "Tests"};
static const unsigned int tabs[] = {0u, 1u, 2u, 3u, 4u};
static kct_guition_wireless_model model;
static unsigned int protocol;
static unsigned int page;
static unsigned int page_count = 1u;
static bool frequencies;
static lv_obj_t *tab_buttons[5];
static lv_obj_t *status_label;
static lv_obj_t *detail_label;
static lv_obj_t *page_label;
static lv_obj_t *mode_label;
static lv_obj_t *mode_button;
static lv_obj_t *previous_button;
static lv_obj_t *next_button;
static lv_obj_t *device_panel;
static lv_obj_t *channel_panel;
static lv_obj_t *test_panel;
static lv_obj_t *rows[4];
static lv_obj_t *row_name[4];
static lv_obj_t *row_detail[4];
static lv_obj_t *row_rssi[4];
static lv_obj_t *row_bar[4];
static lv_obj_t *cards[14];
static lv_obj_t *card_channel[14];
static lv_obj_t *card_frequency[14];
static lv_obj_t *card_rssi[14];
static lv_obj_t *card_count[14];
static lv_obj_t *empty_label;

static lv_obj_t *kct_guition_wireless_small_label(lv_obj_t *parent, int x, int y,
    const char *text, uint32_t colour)
{
    lv_obj_t *label = kct_guition_wireless_label(parent, x, y, text, colour);
    if(label != NULL)
    {
        lv_obj_set_style_text_font(label, &lv_font_montserrat_12, 0);
    }
    return label;
}

static lv_obj_t *kct_guition_wireless_button(lv_obj_t *parent, int x, int y, int width,
    const char *caption, lv_obj_t **label, lv_event_cb_t callback, void *argument)
{
    lv_obj_t *button = kct_guition_wireless_panel(parent, x, y, width, 32, 0x263b50u, 6, true);
    if(button == NULL)
    {
        return NULL;
    }
    lv_obj_t *text = kct_guition_wireless_label(button, 0, 0, caption, 0xe7f0f8u);
    if(text == NULL)
    {
        return NULL;
    }
    lv_obj_center(text);
    if(label != NULL)
    {
        *label = text;
    }
    lv_obj_add_event_cb(button, callback, LV_EVENT_CLICKED, argument);
    return button;
}

static uint32_t kct_guition_wireless_rssi_colour(int rssi)
{
    return rssi >= -65 ? 0x6ee7aeu : (rssi >= -80 ? 0xffc266u : 0xf18b92u);
}

static void kct_guition_wireless_update(void)
{
    kct_guition_wireless_status status;
    kct_guition_wireless_radio_status(&status);
    const bool tests = protocol == 4u;
    const bool channels = !tests && (frequencies || protocol >= KCT_WIRELESS_PROTOCOLS);
    const bool devices = !tests && !channels;
    const uint32_t accent = accents[protocol];
    char text[96];
    for(unsigned int index = 0u; index < 5u; index++)
    {
        kct_guition_wireless_colour(tab_buttons[index], index == protocol ? 0x365771u : 0x203247u);
    }
    lv_obj_set_style_text_color(status_label, lv_color_hex(accent), 0);
    kct_guition_wireless_visible(device_panel, devices);
    kct_guition_wireless_visible(channel_panel, channels);
    kct_guition_wireless_visible(test_panel, tests);
    kct_guition_wireless_visible(mode_button, protocol < KCT_WIRELESS_PROTOCOLS);
    kct_guition_wireless_visible(previous_button, !tests);
    kct_guition_wireless_visible(next_button, !tests);
    kct_guition_wireless_visible(page_label, !tests);
    if(tests)
    {
        kct_guition_wireless_text(status_label, "SIGNAL LAB / RESERVED");
        kct_guition_wireless_text(detail_label, "No test transmissions enabled in this version.");
        return;
    }
    if(protocol == KCT_WIRELESS_WIFI)
    {
        snprintf(text, sizeof(text), "Wi-Fi  |  %zu APs  |  %u scans", model.counts[protocol],
            status.scan_count);
    }
    else if(protocol == KCT_WIRELESS_BLE)
    {
        snprintf(text, sizeof(text), "BLE  |  FREQUENCY REFERENCE ONLY");
    }
    else if(protocol == KCT_WIRELESS_ESPNOW)
    {
        snprintf(text, sizeof(text), "ESP-NOW  |  %zu recent senders", model.counts[protocol]);
    }
    else
    {
        snprintf(text, sizeof(text), "CLASSIC  |  FREQUENCY REFERENCE ONLY");
    }
    kct_guition_wireless_text(status_label, text);
    if(protocol == KCT_WIRELESS_WIFI)
    {
        if(status.wifi_error != 0)
        {
            snprintf(text, sizeof(text), "Wi-Fi error: %s", esp_err_to_name(status.wifi_error));
        }
        else if(!status.wifi_ready)
        {
            snprintf(text, sizeof(text), "Starting Wi-Fi radio...");
        }
        else
        {
            snprintf(text, sizeof(text), "%s  |  CH %u-%u  |  2.4 GHz only",
                status.wifi_scanning ? "Passive scan" : "Between scans", status.first_channel,
                status.first_channel + status.channel_count - 1u);
        }
    }
    else if(protocol == KCT_WIRELESS_BLE)
    {
        snprintf(text, sizeof(text), "Bluetooth disabled in firmware. No live RSSI.");
    }
    else if(protocol == KCT_WIRELESS_ESPNOW)
    {
        if(status.espnow_error != 0)
        {
            snprintf(text, sizeof(text), "ESP-NOW error: %s", esp_err_to_name(status.espnow_error));
        }
        else if(status.listening_channel != 0u)
        {
            snprintf(text, sizeof(text), "Listening CH %u / %u MHz  |  RX only",
                status.listening_channel,
                kct_guition_wireless_frequency(protocol, status.listening_channel));
        }
        else
        {
            snprintf(text, sizeof(text), "%s  |  RX only",
                status.espnow_ready ? "Waiting / Wi-Fi scanning" : "Starting ESP-NOW");
        }
    }
    else
    {
        snprintf(text, sizeof(text), "ESP32-S3 has no BR/EDR radio. No live RSSI.");
    }
    kct_guition_wireless_text(detail_label, text);
    if(channels)
    {
        const unsigned int total = protocol == KCT_WIRELESS_CLASSIC ? 79u :
            (protocol == KCT_WIRELESS_BLE ? 40u : 14u);
        page_count = (total + 13u) / 14u;
        if(page >= page_count)
        {
            page = page_count - 1u;
        }
        for(unsigned int index = 0u; index < 14u; index++)
        {
            const unsigned int offset = page * 14u + index;
            const unsigned int channel = offset + (total == 14u ? 1u : 0u);
            kct_guition_wireless_visible(cards[index], offset < total);
            if(offset >= total)
            {
                continue;
            }
            snprintf(text, sizeof(text), "CH %u", channel);
            kct_guition_wireless_text(card_channel[index], text);
            snprintf(text, sizeof(text), "%u MHz", kct_guition_wireless_frequency(protocol, channel));
            kct_guition_wireless_text(card_frequency[index], text);
            unsigned int count = 0u;
            int strongest = -128;
            if(total == 14u)
            {
                for(size_t item = 0u; item < model.counts[protocol]; item++)
                {
                    const kct_guition_wireless_observation *entry = &model.entries[protocol][item];
                    if(entry->channel == channel)
                    {
                        count++;
                        if(entry->rssi > strongest)
                        {
                            strongest = entry->rssi;
                        }
                    }
                }
            }
            const bool allowed = total == 14u && status.wifi_ready && channel >= status.first_channel &&
                channel < status.first_channel + status.channel_count;
            if(count != 0u)
            {
                snprintf(text, sizeof(text), "%d dBm", strongest);
                lv_obj_set_style_text_color(card_rssi[index],
                    lv_color_hex(kct_guition_wireless_rssi_colour(strongest)), 0);
            }
            else
            {
                snprintf(text, sizeof(text), "-- dBm");
                lv_obj_set_style_text_color(card_rssi[index], lv_color_hex(0x879cb0u), 0);
            }
            kct_guition_wireless_text(card_rssi[index], text);
            if(total == 14u)
            {
                if(allowed)
                {
                    snprintf(text, sizeof(text), "%u seen", count);
                }
                else
                {
                    snprintf(text, sizeof(text), "Disabled");
                }
            }
            else if(protocol == KCT_WIRELESS_BLE)
            {
                snprintf(text, sizeof(text), "%s", channel >= 37u ? "ADV" : "DATA");
            }
            else
            {
                snprintf(text, sizeof(text), "Reference");
            }
            kct_guition_wireless_text(card_count[index], text);
            kct_guition_wireless_colour(cards[index], count != 0u ? 0x243c50u : 0x192c40u);
        }
    }
    else
    {
        uint8_t indices[KCT_WIRELESS_CAPACITY];
        const size_t count = kct_guition_wireless_rank(&model, protocol, indices);
        page_count = count == 0u ? 1u : (unsigned int)(count + 3u) / 4u;
        if(page >= page_count)
        {
            page = page_count - 1u;
        }
        kct_guition_wireless_visible(empty_label, count == 0u);
        for(unsigned int row = 0u; row < 4u; row++)
        {
            const size_t offset = page * 4u + row;
            kct_guition_wireless_visible(rows[row], offset < count);
            if(offset >= count)
            {
                continue;
            }
            const kct_guition_wireless_observation *entry = &model.entries[protocol][indices[offset]];
            if(entry->name[0] != '\0')
            {
                snprintf(text, sizeof(text), "%.24s", entry->name);
            }
            else
            {
                snprintf(text, sizeof(text), "%s", protocol == KCT_WIRELESS_WIFI ? "Hidden / unnamed AP" :
                    "ESP-NOW sender");
            }
            kct_guition_wireless_text(row_name[row], text);
            const uint8_t *a = entry->address;
            snprintf(text, sizeof(text), "%02X:%02X:%02X:%02X:%02X:%02X  |  CH %u / %u MHz",
                a[0], a[1], a[2], a[3], a[4], a[5], entry->channel,
                kct_guition_wireless_frequency(protocol, entry->channel));
            kct_guition_wireless_text(row_detail[row], text);
            snprintf(text, sizeof(text), "%d dBm", entry->rssi);
            kct_guition_wireless_text(row_rssi[row], text);
            const uint32_t colour = kct_guition_wireless_rssi_colour(entry->rssi);
            lv_obj_set_style_text_color(row_rssi[row], lv_color_hex(colour), 0);
            lv_obj_set_style_bg_color(row_bar[row], lv_color_hex(colour), LV_PART_INDICATOR);
            lv_bar_set_value(row_bar[row], (int32_t)kct_guition_wireless_strength(entry->rssi), LV_ANIM_OFF);
        }
    }
    kct_guition_wireless_text(mode_label, channels ? "DEVICES" : "CHANNELS");
    snprintf(text, sizeof(text), "%u/%u  |  drops %u", page + 1u, page_count, status.dropped);
    kct_guition_wireless_text(page_label, text);
}

static void kct_guition_wireless_select(lv_event_t *event)
{
    const unsigned int *selection = lv_event_get_user_data(event);
    protocol = *selection;
    frequencies = false;
    page = 0u;
    kct_guition_wireless_update();
}

static void kct_guition_wireless_toggle(lv_event_t *event)
{
    (void)event;
    frequencies = !frequencies;
    page = 0u;
    kct_guition_wireless_update();
}

static void kct_guition_wireless_previous(lv_event_t *event)
{
    (void)event;
    if(page > 0u)
    {
        page--;
    }
    kct_guition_wireless_update();
}

static void kct_guition_wireless_next(lv_event_t *event)
{
    (void)event;
    if(page + 1u < page_count)
    {
        page++;
    }
    kct_guition_wireless_update();
}

static void kct_guition_wireless_refresh(lv_timer_t *timer)
{
    (void)timer;
    kct_guition_wireless_radio_collect(&model);
    kct_guition_wireless_update();
}

/// @brief Create a fixed-object LVGL dashboard; update only metadata and bar values.
static esp_err_t kct_guition_wireless_create_screen(void)
{
    lv_obj_t *screen = lv_screen_active();
    kct_guition_wireless_colour(screen, 0x101d2cu);
    lv_obj_set_scrollable(screen, false);
    lv_obj_t *title = kct_guition_wireless_label(screen, 8, 4, "KCT  /  RF OBSERVATORY", 0xdef3f8u);
    lv_obj_t *badge = kct_guition_wireless_panel(screen, 350, 4, 122, 24, 0x214638u, 5, false);
    if(title == NULL || badge == NULL)
    {
        return ESP_ERR_NO_MEM;
    }
    lv_obj_set_style_text_font(title, &lv_font_montserrat_20, 0);
    lv_obj_t *badge_text = kct_guition_wireless_small_label(badge, 0, 0, "PASSIVE RX", 0x8aefbdu);
    if(badge_text == NULL)
    {
        return ESP_ERR_NO_MEM;
    }
    lv_obj_center(badge_text);
    for(unsigned int index = 0u; index < 5u; index++)
    {
        tab_buttons[index] = kct_guition_wireless_button(screen, 5 + (int)index * 95, 33, 90,
            names[index], NULL, kct_guition_wireless_select, (void *)&tabs[index]);
        if(tab_buttons[index] == NULL)
        {
            return ESP_ERR_NO_MEM;
        }
    }
    status_label = kct_guition_wireless_label(screen, 8, 69, "", 0x37d7e5u);
    detail_label = kct_guition_wireless_small_label(screen, 8, 86, "", 0xa5b8cdu);
    device_panel = kct_guition_wireless_panel(screen, 5, 104, 470, 130, 0x101d2cu, 0, false);
    channel_panel = kct_guition_wireless_panel(screen, 5, 104, 470, 130, 0x101d2cu, 0, false);
    test_panel = kct_guition_wireless_panel(screen, 5, 104, 470, 160, 0x101d2cu, 0, false);
    if(status_label == NULL || detail_label == NULL || device_panel == NULL || channel_panel == NULL ||
        test_panel == NULL)
    {
        return ESP_ERR_NO_MEM;
    }
    empty_label = kct_guition_wireless_label(device_panel, 0, 0, "No recent observations", 0xa5b8cdu);
    if(empty_label == NULL)
    {
        return ESP_ERR_NO_MEM;
    }
    lv_obj_center(empty_label);
    for(unsigned int index = 0u; index < 4u; index++)
    {
        rows[index] = kct_guition_wireless_panel(device_panel, 0, (int)index * 33, 470, 31,
            0x1c3044u, 5, false);
        if(rows[index] == NULL)
        {
            return ESP_ERR_NO_MEM;
        }
        row_name[index] = kct_guition_wireless_label(rows[index], 7, 0, "", 0xe5eff8u);
        row_detail[index] = kct_guition_wireless_small_label(rows[index], 7, 16, "", 0xa5b8cdu);
        row_rssi[index] = kct_guition_wireless_label(rows[index], 390, 0, "", 0x6ee7aeu);
        row_bar[index] = lv_bar_create(rows[index]);
        if(row_name[index] == NULL || row_detail[index] == NULL || row_rssi[index] == NULL ||
            row_bar[index] == NULL)
        {
            return ESP_ERR_NO_MEM;
        }
        lv_obj_remove_style_all(row_bar[index]);
        lv_obj_set_clickable(row_bar[index], false);
        lv_obj_set_pos(row_bar[index], 390, 19);
        lv_obj_set_size(row_bar[index], 72, 6);
        kct_guition_wireless_colour(row_bar[index], 0x31465au);
        lv_obj_set_style_radius(row_bar[index], 3, 0);
        lv_obj_set_style_bg_opa(row_bar[index], LV_OPA_COVER, LV_PART_INDICATOR);
        lv_obj_set_style_radius(row_bar[index], 3, LV_PART_INDICATOR);
        lv_bar_set_range(row_bar[index], 0, 100);
    }
    for(unsigned int index = 0u; index < 14u; index++)
    {
        cards[index] = kct_guition_wireless_panel(channel_panel, (int)(index % 7u) * 67,
            (int)(index / 7u) * 65, 64, 62, 0x192c40u, 5, false);
        if(cards[index] == NULL)
        {
            return ESP_ERR_NO_MEM;
        }
        card_channel[index] = kct_guition_wireless_label(cards[index], 4, 2, "", 0xe5eff8u);
        card_frequency[index] = kct_guition_wireless_small_label(cards[index], 3, 19, "", 0xa5b8cdu);
        card_rssi[index] = kct_guition_wireless_small_label(cards[index], 4, 33, "", 0x879cb0u);
        card_count[index] = kct_guition_wireless_small_label(cards[index], 3, 47, "", 0xa5b8cdu);
        if(card_channel[index] == NULL || card_frequency[index] == NULL || card_rssi[index] == NULL ||
            card_count[index] == NULL)
        {
            return ESP_ERR_NO_MEM;
        }
    }
    static const char *const test_names[] =
    {
        "01  Wi-Fi signal tests", "02  ESP-NOW signal tests", "03  BLE (disabled)", "04  Classic (external radio)"
    };
    for(unsigned int index = 0u; index < 4u; index++)
    {
        lv_obj_t *card = kct_guition_wireless_panel(test_panel, (int)(index % 2u) * 236,
            (int)(index / 2u) * 76, 232, 71, 0x1c3044u, 6, false);
        if(card == NULL || kct_guition_wireless_label(card, 8, 10, test_names[index], 0xdce8f4u) == NULL ||
            kct_guition_wireless_small_label(card, 8, 39, "RESERVED / NOT IMPLEMENTED", 0xa5b8cdu) == NULL)
        {
            return ESP_ERR_NO_MEM;
        }
    }
    mode_button = kct_guition_wireless_button(screen, 5, 237, 114, "CHANNELS", &mode_label,
        kct_guition_wireless_toggle, NULL);
    previous_button = kct_guition_wireless_button(screen, 125, 237, 70, "PREV", NULL,
        kct_guition_wireless_previous, NULL);
    next_button = kct_guition_wireless_button(screen, 201, 237, 70, "NEXT", NULL,
        kct_guition_wireless_next, NULL);
    page_label = kct_guition_wireless_small_label(screen, 282, 247, "", 0xa5b8cdu);
    if(mode_button == NULL || previous_button == NULL || next_button == NULL || page_label == NULL)
    {
        return ESP_ERR_NO_MEM;
    }
    kct_guition_wireless_update();
    return ESP_OK;
}

static esp_err_t kct_guition_wireless_run(kct_timer *timer)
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

    if(result == ESP_OK && (session.touch_display.detected_touch_controller !=
        KCT_TOUCH_CONTROLLERS_CONTROLLER_GT911 ||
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
        lv_indev_set_read_cb(graphics.lvgl_input, kct_guition_wireless_read_touch);
        result = kct_guition_wireless_create_screen();
    }

    if(result == ESP_OK)
    {
        animation = lv_timer_create(kct_guition_wireless_refresh, 250u, NULL);
        if(animation == NULL)
        {
            result = ESP_ERR_NO_MEM;
        }
    }

    if(result == ESP_OK)
    {
        result = kct_guition_wireless_radio_start();
        if(result != ESP_OK)
        {
            fprintf(stderr, "Radio startup: %s\n", esp_err_to_name(result));
        }
        puts("KCT RF Observatory: passive discovery; no signal tests implemented.");
        result = kct_guition_wireless_run(timer);
        kct_guition_wireless_radio_stop();
    }

    fprintf(stderr, "Wireless monitor stopped: %s\n", esp_err_to_name(result));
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
