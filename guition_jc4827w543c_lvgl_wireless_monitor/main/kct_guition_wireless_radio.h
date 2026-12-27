///
/// @file kct_guition_wireless_radio.h
///
/// @brief Receive-only Wi-Fi and ESP-NOW discovery interface.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#pragma once

#include <stdbool.h>

#include "esp_err.h"
#include "kct_guition_wireless_model.h"

typedef struct
{
    unsigned int first_channel;
    unsigned int channel_count;
    unsigned int listening_channel;
    unsigned int scan_count;
    unsigned int dropped;
    int wifi_error;
    int espnow_error;
    bool wifi_ready;
    bool espnow_ready;
    bool wifi_scanning;
} kct_guition_wireless_status;

esp_err_t kct_guition_wireless_radio_start(void);

void kct_guition_wireless_radio_stop(void);

void kct_guition_wireless_radio_status(kct_guition_wireless_status *status);

void kct_guition_wireless_radio_collect(kct_guition_wireless_model *model);

// End of file.
