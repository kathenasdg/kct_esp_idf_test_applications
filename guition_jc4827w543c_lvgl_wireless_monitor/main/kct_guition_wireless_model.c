///
/// @file kct_guition_wireless_model.c
///
/// @brief Wireless metadata, channel mapping and observation retention.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <string.h>

#include "kct_guition_wireless_model.h"

unsigned int kct_guition_wireless_frequency(unsigned int protocol, unsigned int channel)
{
    switch(protocol)
    {
        case KCT_WIRELESS_WIFI:
        case KCT_WIRELESS_ESPNOW:
            if(channel == 14u)
            {
                return 2484u;
            }
            return channel >= 1u && channel <= 13u ? 2407u + channel * 5u : 0u;
        case KCT_WIRELESS_BLE:
            if(channel == 37u)
            {
                return 2402u;
            }
            if(channel == 38u)
            {
                return 2426u;
            }
            if(channel == 39u)
            {
                return 2480u;
            }
            if(channel <= 10u)
            {
                return 2404u + channel * 2u;
            }
            return channel <= 36u ? 2406u + channel * 2u : 0u;
        case KCT_WIRELESS_CLASSIC:
            return channel < 79u ? 2402u + channel : 0u;
        default:
            return 0u;
    }
}

unsigned int kct_guition_wireless_strength(int rssi)
{
    if(rssi <= -100)
    {
        return 0u;
    }
    if(rssi >= -30)
    {
        return 100u;
    }
    return (unsigned int)(rssi + 100) * 100u / 70u;
}

void kct_guition_wireless_name(char destination[KCT_WIRELESS_NAME_SIZE],
    const uint8_t *source, size_t length)
{
    size_t index = 0u;
    if(source != NULL)
    {
        while(index < length && index < KCT_WIRELESS_NAME_SIZE - 1u && source[index] != 0u)
        {
            destination[index] = source[index] >= 32u && source[index] <= 126u ?
                (char)source[index] : '?';
            index++;
        }
    }
    destination[index] = '\0';
}

void kct_guition_wireless_record(kct_guition_wireless_model *model,
    const kct_guition_wireless_observation *observation)
{
    const unsigned int protocol = observation->protocol;
    if(protocol >= KCT_WIRELESS_PROTOCOLS || observation->rssi > 0 || observation->rssi < -127)
    {
        return;
    }

    kct_guition_wireless_observation *entries = model->entries[protocol];
    const size_t count = model->counts[protocol];
    size_t oldest = 0u;
    for(size_t index = 0u; index < count; index++)
    {
        if(memcmp(entries[index].address, observation->address, 6u) == 0)
        {
            char previous_name[KCT_WIRELESS_NAME_SIZE];
            memcpy(previous_name, entries[index].name, sizeof(previous_name));
            entries[index] = *observation;
            if(entries[index].name[0] == '\0')
            {
                memcpy(entries[index].name, previous_name, sizeof(previous_name));
            }
            return;
        }
        if(observation->seconds - entries[index].seconds >
            observation->seconds - entries[oldest].seconds)
        {
            oldest = index;
        }
    }
    if(count < KCT_WIRELESS_CAPACITY)
    {
        oldest = count;
        model->counts[protocol]++;
    }
    entries[oldest] = *observation;
}

void kct_guition_wireless_expire(kct_guition_wireless_model *model, uint32_t seconds)
{
    for(size_t protocol = 0u; protocol < KCT_WIRELESS_PROTOCOLS; protocol++)
    {
        size_t index = 0u;
        while(index < model->counts[protocol])
        {
            if(seconds - model->entries[protocol][index].seconds >= KCT_WIRELESS_EXPIRY_SECONDS)
            {
                model->entries[protocol][index] = model->entries[protocol][--model->counts[protocol]];
            }
            else
            {
                index++;
            }
        }
    }
}

size_t kct_guition_wireless_rank(const kct_guition_wireless_model *model,
    unsigned int protocol, uint8_t indices[KCT_WIRELESS_CAPACITY])
{
    if(protocol >= KCT_WIRELESS_PROTOCOLS)
    {
        return 0u;
    }
    const size_t count = model->counts[protocol];
    for(size_t index = 0u; index < count; index++)
    {
        size_t position = index;
        while(position > 0u && model->entries[protocol][indices[position - 1u]].rssi <
            model->entries[protocol][index].rssi)
        {
            indices[position] = indices[position - 1u];
            position--;
        }
        indices[position] = (uint8_t)index;
    }
    return count;
}

// End of file.
