///
/// @file kct_guition_wireless_model_test.c
///
/// @brief Native regression tests for wireless metadata and frequency mapping.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kct_guition_wireless_model.h"

static void kct_unit_test_check(int condition, const char *message)
{
    if(!condition)
    {
        fprintf(stderr, "FAIL: %s\n", message);
        exit(EXIT_FAILURE);
    }
}

static void kct_guition_wireless_test_frequencies(void)
{
    for(unsigned int channel = 1u; channel <= 13u; channel++)
    {
        kct_unit_test_check(kct_guition_wireless_frequency(KCT_WIRELESS_WIFI, channel) == 2407u + 5u * channel,
            "Wi-Fi channel mapping");
        kct_unit_test_check(kct_guition_wireless_frequency(KCT_WIRELESS_ESPNOW, channel) == 2407u + 5u * channel,
            "ESP-NOW channel mapping");
    }
    kct_unit_test_check(kct_guition_wireless_frequency(KCT_WIRELESS_WIFI, 14u) == 2484u, "Wi-Fi channel 14 exception");
    kct_unit_test_check(kct_guition_wireless_frequency(KCT_WIRELESS_WIFI, 0u) == 0u &&
            kct_guition_wireless_frequency(KCT_WIRELESS_WIFI, 15u) == 0u,
        "invalid Wi-Fi channel");
    unsigned int frequencies[40] = {0};
    for(unsigned int channel = 0u; channel < 40u; channel++)
    {
        const unsigned int mhz = kct_guition_wireless_frequency(KCT_WIRELESS_BLE, channel);
        kct_unit_test_check(mhz >= 2402u && mhz <= 2480u && mhz % 2u == 0u, "BLE band");
        frequencies[(mhz - 2402u) / 2u]++;
    }
    for(unsigned int index = 0u; index < 40u; index++)
    {
        kct_unit_test_check(frequencies[index] == 1u, "all BLE frequencies exactly once");
    }
    kct_unit_test_check(kct_guition_wireless_frequency(KCT_WIRELESS_BLE, 37u) == 2402u &&
            kct_guition_wireless_frequency(KCT_WIRELESS_BLE, 38u) == 2426u &&
            kct_guition_wireless_frequency(KCT_WIRELESS_BLE, 39u) == 2480u &&
            kct_guition_wireless_frequency(KCT_WIRELESS_BLE, 40u) == 0u,
        "BLE advertising mapping");
    for(unsigned int channel = 0u; channel < 79u; channel++)
    {
        kct_unit_test_check(kct_guition_wireless_frequency(KCT_WIRELESS_CLASSIC, channel) == 2402u + channel,
            "Classic reference mapping");
    }
    kct_unit_test_check(kct_guition_wireless_frequency(KCT_WIRELESS_CLASSIC, 79u) == 0u &&
            kct_guition_wireless_frequency(42u, 1u) == 0u,
        "invalid reference");
}

static void kct_guition_wireless_test_records(void)
{
    kct_guition_wireless_model model = {0};
    kct_guition_wireless_observation observation = {.rssi = -75, .seconds = 10u};
    strcpy(observation.name, "AP");
    kct_guition_wireless_record(&model, &observation);
    observation.rssi = -40;
    observation.seconds = 11u;
    observation.name[0] = '\0';
    kct_guition_wireless_record(&model, &observation);
    kct_unit_test_check(model.counts[0] == 1u && model.entries[0][0].rssi == -40 &&
            strcmp(model.entries[0][0].name, "AP") == 0,
        "update and retain name");
    observation.protocol = KCT_WIRELESS_ESPNOW;
    kct_guition_wireless_record(&model, &observation);
    observation.address[0] = 1u;
    kct_guition_wireless_record(&model, &observation);
    kct_unit_test_check(model.counts[0] == 1u && model.counts[1] == 2u, "separate protocols and addresses");
    observation.rssi = 127;
    observation.address[0] = 9u;
    kct_guition_wireless_record(&model, &observation);
    kct_unit_test_check(model.counts[1] == 2u, "ignore unavailable RSSI");
    observation.protocol = KCT_WIRELESS_BLE;
    observation.rssi = -40;
    kct_guition_wireless_record(&model, &observation);
    observation.protocol = KCT_WIRELESS_CLASSIC;
    kct_guition_wireless_record(&model, &observation);
    uint8_t indices[KCT_WIRELESS_CAPACITY];
    kct_unit_test_check(kct_guition_wireless_rank(&model, KCT_WIRELESS_BLE, indices) == 0u &&
            model.counts[KCT_WIRELESS_WIFI] == 1u && model.counts[KCT_WIRELESS_ESPNOW] == 2u,
        "BLE reference cannot retain observations");
    kct_unit_test_check(kct_guition_wireless_rank(&model, KCT_WIRELESS_CLASSIC, indices) == 0u,
        "no fabricated Classic observations");
    kct_guition_wireless_expire(&model, 55u);
    kct_unit_test_check(model.counts[0] == 1u, "retain before expiry");
    kct_guition_wireless_expire(&model, 56u);
    kct_unit_test_check(model.counts[0] == 0u && model.counts[1] == 0u, "expire at threshold");
    observation.protocol = KCT_WIRELESS_ESPNOW;
    observation.seconds = UINT32_MAX - 20u;
    kct_guition_wireless_record(&model, &observation);
    kct_guition_wireless_expire(&model, 10u);
    kct_unit_test_check(model.counts[KCT_WIRELESS_ESPNOW] == 1u, "clock wrap retention");
    kct_guition_wireless_expire(&model, 24u);
    kct_unit_test_check(model.counts[KCT_WIRELESS_ESPNOW] == 0u, "clock wrap expiration");
}

static void kct_guition_wireless_test_capacity(void)
{
    kct_guition_wireless_model model = {0};
    kct_guition_wireless_observation observation = {0};
    for(unsigned int index = 0u; index <= KCT_WIRELESS_CAPACITY; index++)
    {
        observation.address[0] = (uint8_t)index;
        observation.seconds = index;
        observation.rssi = (int8_t)(-100 + (int)index);
        kct_guition_wireless_record(&model, &observation);
    }
    uint8_t indices[KCT_WIRELESS_CAPACITY];
    const size_t count = kct_guition_wireless_rank(&model, KCT_WIRELESS_WIFI, indices);
    kct_unit_test_check(count == KCT_WIRELESS_CAPACITY &&
            model.entries[0][indices[0]].address[0] == KCT_WIRELESS_CAPACITY,
        "bounded table and strongest first");
    for(size_t index = 1u; index < count; index++)
    {
        kct_unit_test_check(model.entries[0][indices[index - 1u]].rssi >= model.entries[0][indices[index]].rssi &&
                model.entries[0][indices[index]].address[0] != 0u,
            "descending RSSI and oldest eviction");
    }
}

static void kct_guition_wireless_test_display(void)
{
    kct_unit_test_check(kct_guition_wireless_strength(-110) == 0u && kct_guition_wireless_strength(-65) == 50u &&
            kct_guition_wireless_strength(-10) == 100u,
        "RSSI visual scale clamps");
    char name[KCT_WIRELESS_NAME_SIZE];
    uint8_t bytes[] = {'A', 0x1bu, 0xffu, 'B', 0u, 'C'};
    kct_guition_wireless_name(name, bytes, sizeof(bytes));
    kct_unit_test_check(strcmp(name, "A??B") == 0, "sanitize broadcast name");
    uint8_t long_name[100];
    memset(long_name, 'X', sizeof(long_name));
    kct_guition_wireless_name(name, long_name, sizeof(long_name));
    kct_unit_test_check(strlen(name) == KCT_WIRELESS_NAME_SIZE - 1u, "name truncation");
    kct_guition_wireless_name(name, NULL, 0u);
    kct_unit_test_check(name[0] == '\0', "unnamed advertisement");
}

int main(void)
{
    kct_guition_wireless_test_frequencies();
    kct_guition_wireless_test_records();
    kct_guition_wireless_test_capacity();
    kct_guition_wireless_test_display();
    puts("PASS: RF channel references, RSSI, names, deduplication, capacity, ranking and expiry.");
    return EXIT_SUCCESS;
}

// End of file.
