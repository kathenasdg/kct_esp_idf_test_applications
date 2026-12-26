///
/// @file kct_guition_witch_audio.c
///
/// @brief Keep blocking I2S transfers outside the LVGL owner task.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <stdio.h>
#include <stdatomic.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"

#include "kct_audio_devices.h"
#include "kct_guition_witch_audio.h"

static kct_audio_devices audio;
static QueueHandle_t mailbox;
static SemaphoreHandle_t finished;
static atomic_bool available;
static int16_t pcm[WITCH_AUDIO_BLOCK * WITCH_AUDIO_CHANNELS];

static void worker(void *arg)
{
    (void)arg;
    witch_sound_state synth = {0};
    witch_sound_command cmd = {0};
    while(true)
    {
        (void)xQueueReceive(mailbox, &cmd, 0);
        if(cmd.stop)
        {
            break;
        }
        witch_sound_render(&synth, &cmd, pcm, WITCH_AUDIO_BLOCK);
        size_t offset = 0;
        while(offset < sizeof(pcm))
        {
            size_t written = 0;
            esp_err_t err = kct_audio_devices_write(&audio, (const uint8_t *)pcm + offset,
                sizeof(pcm) - offset, &written, 20u);
            if(err != ESP_OK && err != ESP_ERR_TIMEOUT)
            {
                fprintf(stderr, "Witch audio stopped: %s\n", esp_err_to_name(err));
                goto done;
            }
            if(written > sizeof(pcm) - offset || written % 4u != 0u)
            {
                goto done;
            }
            offset += written;
            if(err == ESP_ERR_TIMEOUT || written == 0u)
            {
                break;
            }
        }
        // DMA normally paces the task. Yield also when a short write occurs.
        vTaskDelay(1u);
    }
done:
    atomic_store(&available, false);
    xSemaphoreGive(finished);
    vTaskDelete(NULL);
}

bool witch_audio_start(void)
{
    esp_err_t err = kct_audio_devices_initialize_from_build_profile(&audio);
    if(err != ESP_OK || !audio.configuration.output_enabled || audio.configuration.input_enabled ||
        audio.configuration.sample_rate_hertz != WITCH_AUDIO_RATE ||
        audio.configuration.bits_per_sample != 16u ||
        audio.configuration.channels != WITCH_AUDIO_CHANNELS)
    {
        fprintf(stderr, "Witch audio unavailable: %s\n",
            esp_err_to_name(err == ESP_OK ? ESP_ERR_NOT_SUPPORTED : err));
        (void)kct_audio_devices_deinitialize(&audio);
        return false;
    }
    mailbox = xQueueCreate(1, sizeof(witch_sound_command));
    finished = xSemaphoreCreateBinary();
    if(mailbox && finished)
    {
        atomic_store(&available, true);
        if(xTaskCreate(worker, "witch_audio", 4096, NULL, 5, NULL) == pdPASS)
        {
            return true;
        }
        atomic_store(&available, false);
    }
    if(mailbox)
    {
        vQueueDelete(mailbox);
    }
    if(finished)
    {
        vSemaphoreDelete(finished);
    }
    mailbox = NULL;
    finished = NULL;
    (void)kct_audio_devices_deinitialize(&audio);
    return false;
}

bool witch_audio_available(void)
{
    return atomic_load(&available);
}

void witch_audio_submit(const witch_sound_command *cmd)
{
    if(mailbox && witch_audio_available())
    {
        (void)xQueueOverwrite(mailbox, cmd);
    }
}

void witch_audio_stop(void)
{
    if(mailbox)
    {
        const witch_sound_command cmd = {.stop = true, .muted = true};
        (void)xQueueOverwrite(mailbox, &cmd);
        (void)xSemaphoreTake(finished, portMAX_DELAY);
        vQueueDelete(mailbox);
        vSemaphoreDelete(finished);
        mailbox = NULL;
        finished = NULL;
    }
    // Setup may have failed before the mailbox was created, leaving driver resources
    // that still need a cleanup retry. Deinitialising a zeroed controller is safe.
    const esp_err_t err = kct_audio_devices_deinitialize(&audio);
    if(err != ESP_OK)
    {
        fprintf(stderr, "Witch audio cleanup failed: %s\n", esp_err_to_name(err));
    }
}

// End of file.
