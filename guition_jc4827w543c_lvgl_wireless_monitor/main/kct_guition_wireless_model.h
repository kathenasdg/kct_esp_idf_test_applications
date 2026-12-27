///
/// @file kct_guition_wireless_model.h
///
/// @brief Bounded wireless observations and channel frequency reference.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#pragma once

#include <stddef.h>
#include <stdint.h>

enum
{
    KCT_WIRELESS_WIFI,
    KCT_WIRELESS_ESPNOW,
    KCT_WIRELESS_BLE,
    KCT_WIRELESS_CLASSIC,
    // Only Wi-Fi and ESP-NOW allocate observation tables and queues.
    KCT_WIRELESS_PROTOCOLS = KCT_WIRELESS_BLE,
    KCT_WIRELESS_CAPACITY = 64,
    KCT_WIRELESS_NAME_SIZE = 33,
    KCT_WIRELESS_EXPIRY_SECONDS = 45
};

typedef struct
{
    uint8_t protocol;
    uint8_t address[6];
    uint8_t channel;
    int8_t rssi;
    char name[KCT_WIRELESS_NAME_SIZE];
    uint32_t seconds;
} kct_guition_wireless_observation;

typedef struct
{
    kct_guition_wireless_observation entries[KCT_WIRELESS_PROTOCOLS][KCT_WIRELESS_CAPACITY];
    size_t counts[KCT_WIRELESS_PROTOCOLS];
} kct_guition_wireless_model;

unsigned int kct_guition_wireless_frequency(unsigned int protocol, unsigned int channel);

unsigned int kct_guition_wireless_strength(int rssi);

void kct_guition_wireless_name(char destination[KCT_WIRELESS_NAME_SIZE], const uint8_t *source, size_t length);

void kct_guition_wireless_record(kct_guition_wireless_model *model,
    const kct_guition_wireless_observation *observation);

void kct_guition_wireless_expire(kct_guition_wireless_model *model, uint32_t seconds);

size_t kct_guition_wireless_rank(const kct_guition_wireless_model *model, unsigned int protocol,
    uint8_t indices[KCT_WIRELESS_CAPACITY]);

// End of file.
