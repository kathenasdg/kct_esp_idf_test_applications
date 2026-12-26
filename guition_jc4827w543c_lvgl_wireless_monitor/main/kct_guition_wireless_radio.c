///
/// @file kct_guition_wireless_radio.c
///
/// @brief Passive protocol discovery and bounded cross-task metadata delivery.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_now.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "nvs_flash.h"
#include "sdkconfig.h"

#include "kct_guition_wireless_radio.h"

// Preserve the world-safe channel plan if the generated SDK configuration
// does not contain the application-specific Kconfig option.
#ifdef CONFIG_KCT_WIRELESS_COUNTRY_CODE
static const char country_code[] = CONFIG_KCT_WIRELESS_COUNTRY_CODE;
#else
static const char country_code[] = "01";
#endif

static QueueHandle_t queues[KCT_WIRELESS_PROTOCOLS];
static atomic_bool stopping;
static atomic_bool worker_running;
static atomic_bool wifi_ready;
static atomic_bool espnow_ready;
static atomic_bool wifi_scanning;
static atomic_uint first_channel;
static atomic_uint channel_count;
static atomic_uint listening_channel;
static atomic_uint scan_count;
static atomic_uint dropped;
static atomic_int wifi_error;
static atomic_int espnow_error;
static wifi_ap_record_t access_points[KCT_WIRELESS_CAPACITY];

static uint32_t kct_guition_wireless_seconds(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000000);
}

/// @brief Callbacks copy only metadata; never wait for the UI or retain payloads.
static void kct_guition_wireless_publish(kct_guition_wireless_observation *observation)
{
    if(atomic_load(&stopping))
    {
        return;
    }
    observation->seconds = kct_guition_wireless_seconds();
    if(xQueueSend(queues[observation->protocol], observation, 0) != pdTRUE)
    {
        atomic_fetch_add(&dropped, 1u);
    }
}

static void kct_guition_wireless_receive(const esp_now_recv_info_t *info,
    const uint8_t *data, int length)
{
    (void)data;
    (void)length;
    if(info == NULL || info->src_addr == NULL || info->rx_ctrl == NULL)
    {
        return;
    }
    kct_guition_wireless_observation observation = {0};
    observation.protocol = KCT_WIRELESS_ESPNOW;
    memcpy(observation.address, info->src_addr, sizeof(observation.address));
    observation.channel = info->rx_ctrl->channel;
    observation.rssi = info->rx_ctrl->rssi;
    kct_guition_wireless_publish(&observation);
}

static void kct_guition_wireless_scan(void)
{
    const wifi_scan_config_t configuration =
    {
        .show_hidden = true,
        .scan_type = WIFI_SCAN_TYPE_PASSIVE,
        .scan_time.passive = 180u
    };
    atomic_store(&wifi_scanning, true);
    atomic_store(&listening_channel, 0u);
    esp_err_t result = esp_wifi_scan_start(&configuration, true);
    if(result == ESP_OK)
    {
        uint16_t count = KCT_WIRELESS_CAPACITY;
        result = esp_wifi_scan_get_ap_records(&count, access_points);
        if(result == ESP_OK)
        {
            for(uint16_t index = 0u; index < count; index++)
            {
                kct_guition_wireless_observation observation = {0};
                observation.protocol = KCT_WIRELESS_WIFI;
                memcpy(observation.address, access_points[index].bssid, sizeof(observation.address));
                observation.channel = access_points[index].primary;
                observation.rssi = access_points[index].rssi;
                kct_guition_wireless_name(observation.name, access_points[index].ssid,
                    sizeof(access_points[index].ssid));
                kct_guition_wireless_publish(&observation);
            }
            atomic_fetch_add(&scan_count, 1u);
        }
    }
    if(result != ESP_OK)
    {
        (void)esp_wifi_clear_ap_list();
    }
    atomic_store(&wifi_error, result);
    atomic_store(&wifi_scanning, false);
}

/// @brief Interleave passive AP scans with an ESP-NOW receive-channel sweep.
static void kct_guition_wireless_worker(void *argument)
{
    (void)argument;
    bool initialized = false;
    bool started = false;
    bool now_initialized = false;
    wifi_init_config_t configuration = WIFI_INIT_CONFIG_DEFAULT();
    esp_err_t result = esp_wifi_init(&configuration);
    initialized = result == ESP_OK;
    if(result == ESP_OK)
    {
        result = esp_wifi_set_storage(WIFI_STORAGE_RAM);
    }
    if(result == ESP_OK)
    {
        result = esp_wifi_set_mode(WIFI_MODE_STA);
    }
    if(result == ESP_OK)
    {
        result = esp_wifi_start();
        started = result == ESP_OK;
    }
    if(result == ESP_OK)
    {
        result = esp_wifi_set_ps(WIFI_PS_NONE);
    }
    if(result == ESP_OK)
    {
        result = esp_wifi_set_country_code(country_code, false);
    }
    wifi_country_t country = {0};
    if(result == ESP_OK)
    {
        result = esp_wifi_get_country(&country);
    }
    atomic_store(&wifi_error, result);
    if(result == ESP_OK)
    {
        atomic_store(&first_channel, country.schan);
        atomic_store(&channel_count, country.nchan);
        atomic_store(&wifi_ready, true);
        result = esp_now_init();
        now_initialized = result == ESP_OK;
        if(result == ESP_OK)
        {
            result = esp_now_register_recv_cb(kct_guition_wireless_receive);
        }
        atomic_store(&espnow_error, result);
        atomic_store(&espnow_ready, result == ESP_OK);
        while(!atomic_load(&stopping))
        {
            kct_guition_wireless_scan();
            for(unsigned int channel = country.schan;
                channel < (unsigned int)country.schan + country.nchan && channel <= 14u &&
                !atomic_load(&stopping); channel++)
            {
                if(atomic_load(&espnow_ready))
                {
                    result = esp_wifi_set_channel((uint8_t)channel, WIFI_SECOND_CHAN_NONE);
                    atomic_store(&espnow_error, result);
                    atomic_store(&listening_channel, result == ESP_OK ? channel : 0u);
                }
                vTaskDelay(pdMS_TO_TICKS(800));
            }
        }
    }
    else
    {
        atomic_store(&espnow_error, result);
    }
    if(now_initialized)
    {
        (void)esp_now_deinit();
    }
    if(started)
    {
        (void)esp_wifi_stop();
    }
    if(initialized)
    {
        (void)esp_wifi_deinit();
    }
    atomic_store(&wifi_ready, false);
    atomic_store(&espnow_ready, false);
    atomic_store(&listening_channel, 0u);
    atomic_store(&worker_running, false);
    vTaskDelete(NULL);
}

esp_err_t kct_guition_wireless_radio_start(void)
{
    // Do not erase NVS automatically on failure.
    esp_err_t result = nvs_flash_init();
    if(result == ESP_OK)
    {
        result = esp_netif_init();
    }
    if(result == ESP_OK)
    {
        result = esp_event_loop_create_default();
    }
    if(result != ESP_OK)
    {
        atomic_store(&wifi_error, result);
        atomic_store(&espnow_error, result);
        return result;
    }
    for(size_t index = 0u; index < KCT_WIRELESS_PROTOCOLS; index++)
    {
        queues[index] = xQueueCreate(KCT_WIRELESS_CAPACITY, sizeof(kct_guition_wireless_observation));
        if(queues[index] == NULL)
        {
            atomic_store(&wifi_error, ESP_ERR_NO_MEM);
            atomic_store(&espnow_error, ESP_ERR_NO_MEM);
            return ESP_ERR_NO_MEM;
        }
    }
    atomic_store(&worker_running, true);
    if(xTaskCreate(kct_guition_wireless_worker, "kct_rf", 6144, NULL, 4, NULL) != pdPASS)
    {
        atomic_store(&worker_running, false);
        atomic_store(&wifi_error, ESP_ERR_NO_MEM);
        atomic_store(&espnow_error, ESP_ERR_NO_MEM);
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

void kct_guition_wireless_radio_stop(void)
{
    atomic_store(&stopping, true);
    while(atomic_load(&worker_running))
    {
        vTaskDelay(pdMS_TO_TICKS(50));
    }
    // Static application lifetime: retain queues until reboot to avoid callback races.
}

void kct_guition_wireless_radio_status(kct_guition_wireless_status *status)
{
    *status = (kct_guition_wireless_status)
    {
        .first_channel = atomic_load(&first_channel),
        .channel_count = atomic_load(&channel_count),
        .listening_channel = atomic_load(&listening_channel),
        .scan_count = atomic_load(&scan_count),
        .dropped = atomic_load(&dropped),
        .wifi_error = atomic_load(&wifi_error),
        .espnow_error = atomic_load(&espnow_error),
        .wifi_ready = atomic_load(&wifi_ready),
        .espnow_ready = atomic_load(&espnow_ready),
        .wifi_scanning = atomic_load(&wifi_scanning)
    };
}

void kct_guition_wireless_radio_collect(kct_guition_wireless_model *model)
{
    for(size_t protocol = 0u; protocol < KCT_WIRELESS_PROTOCOLS; protocol++)
    {
        kct_guition_wireless_observation observation;
        for(size_t index = 0u; index < KCT_WIRELESS_CAPACITY && queues[protocol] != NULL; index++)
        {
            if(xQueueReceive(queues[protocol], &observation, 0) != pdTRUE)
            {
                break;
            }
            kct_guition_wireless_record(model, &observation);
        }
    }
    kct_guition_wireless_expire(model, kct_guition_wireless_seconds());
}

// End of file.
