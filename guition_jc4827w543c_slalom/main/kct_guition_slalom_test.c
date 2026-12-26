///
/// @file kct_guition_slalom_test.c
///
/// @brief Initialise the hardware and run the Slalom game.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <stdio.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "freertos/event_groups.h"

#include "esp_err.h"
#include "esp_heap_caps.h"
#include "sdkconfig.h"
#include "driver/i2c_master.h"

#include "kct_timers.h"
#include "kct_device_configuration.h"
#include "kct_device_session.h"
#include "kct_touch_controllers.h"
#include "kct_guition_slalom_scene.h"
#include "kct_guition_slalom_sound.h"
#include "kct_audio_devices.h"

static kct_device_session session = {0};
// The live scene is protected by a short mutex. Only the graphics task uses its snapshot.
static kct_guition_slalom_scene scene = {0};
static kct_guition_slalom_scene render_scene = {0};
static StaticSemaphore_t scene_lock_storage;
static SemaphoreHandle_t scene_lock;
static StaticEventGroup_t task_events_storage;
static EventGroupHandle_t task_events;

enum
{
    STOP_REQUEST = 1u << 0,
    PHYSICS_DONE = 1u << 1,
    GRAPHICS_DONE = 1u << 2,
    AUDIO_DONE = 1u << 3
};

#if defined(CONFIG_FREERTOS_UNICORE) && CONFIG_FREERTOS_UNICORE
#define KCT_SLALOM_GRAPHICS_CORE 0
#else
#define KCT_SLALOM_GRAPHICS_CORE 1
#endif

static void lock_scene(void)
{
    xSemaphoreTake(scene_lock, portMAX_DELAY);
}

static void unlock_scene(void)
{
    xSemaphoreGive(scene_lock);
}

static bool stopping(void)
{
    return (xEventGroupGetBits(task_events) & STOP_REQUEST) != 0;
}

static void stop_tasks(const char *operation, esp_err_t result)
{
    fprintf(stderr, "%s failed: %s\n", operation, esp_err_to_name(result));
    xEventGroupSetBits(task_events, STOP_REQUEST);
}
static uint16_t *render_pixels;
static kct_audio_devices audio = {0};
static int16_t *sound_pcm;
static bool audio_ready;
static size_t sound_bytes, sound_offset;
static kct_guition_slalom_sound playing_sound;

static void kct_guition_slalom_audio_stop(void)
{
    const esp_err_t result = kct_audio_devices_deinitialize(&audio);
    if(result != ESP_OK)
    {
        fprintf(stderr, "Audio cleanup failed: %s\n", esp_err_to_name(result));
    }
    heap_caps_free(sound_pcm);
    sound_pcm = NULL;
    audio_ready = false;
    sound_bytes = sound_offset = 0;
    playing_sound = KCT_SLALOM_SOUND_NONE;
}

static void kct_guition_slalom_audio_start(void)
{
    const size_t bytes = KCT_SLALOM_AUDIO_MAX_FRAMES * KCT_SLALOM_AUDIO_CHANNELS * sizeof(*sound_pcm);
    sound_pcm = heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if(!sound_pcm)
    {
        fprintf(stderr, "Audio disabled: no PSRAM for sound effects.\n");
        return;
    }
    esp_err_t result = kct_audio_devices_initialize_from_build_profile(&audio);
    if(result == ESP_OK && (!audio.configuration.output_enabled || audio.configuration.input_enabled ||
        audio.configuration.sample_rate_hertz != KCT_SLALOM_AUDIO_RATE ||
        audio.configuration.bits_per_sample != 16u || audio.configuration.channels != KCT_SLALOM_AUDIO_CHANNELS))
    {
        result = ESP_ERR_NOT_SUPPORTED;
    }
    if(result != ESP_OK)
    {
        fprintf(stderr, "Audio disabled: %s\n", esp_err_to_name(result));
        kct_guition_slalom_audio_stop();
        return;
    }
    audio_ready = true;
}

/// @brief Feed pending samples from the audio task without blocking other tasks.
static void kct_guition_slalom_play_sound(void)
{
    lock_scene();
    const kct_guition_slalom_sound sound = kct_guition_slalom_scene_take_sound(&scene);
    const bool muted = scene.muted;
    unlock_scene();
    if(!audio_ready || muted)
    {
        sound_bytes = sound_offset = 0;
        playing_sound = KCT_SLALOM_SOUND_NONE;
        return;
    }
    // A fall or cheer can replace a turn sound, but turns cannot interrupt a cheer.
    if(sound != KCT_SLALOM_SOUND_NONE && (sound_offset == sound_bytes || sound > playing_sound))
    {
        const size_t frames = kct_guition_slalom_sound_render(sound, sound_pcm, KCT_SLALOM_AUDIO_MAX_FRAMES);
        sound_bytes = frames * KCT_SLALOM_AUDIO_CHANNELS * sizeof(*sound_pcm);
        sound_offset = 0;
        playing_sound = sound;
    }
    if(sound_offset == sound_bytes)
    {
        return;
    }
    // A mute or a stop request may have arrived while synthesising a sound.
    lock_scene();
    const bool now_muted = scene.muted;
    unlock_scene();
    if(now_muted || stopping())
    {
        sound_bytes = sound_offset = 0;
        playing_sound = KCT_SLALOM_SOUND_NONE;
        return;
    }
    size_t written = 0;
    const size_t remaining = sound_bytes - sound_offset;
    const esp_err_t result = kct_audio_devices_write(&audio,
        (const uint8_t *)sound_pcm + sound_offset, remaining, &written, 0);
    if((result != ESP_OK && result != ESP_ERR_TIMEOUT) || written > remaining ||
        written % (KCT_SLALOM_AUDIO_CHANNELS * sizeof(*sound_pcm)) != 0)
    {
        fprintf(stderr, "Audio stopped: %s\n", esp_err_to_name(result));
        kct_guition_slalom_audio_stop();
        lock_scene();
        kct_guition_slalom_scene_set_audio_available(&scene, false);
        unlock_scene();
        return;
    }
    // Keep the unwritten samples for the next audio pass rather than cutting cheers short.
    sound_offset += written;
}

static const uint64_t frame_period_microseconds = 16667u;
static const uint64_t touch_period_microseconds = KCT_SLALOM_STEP_US;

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
        configuration.panel_width_pixels != KCT_SLALOM_WIDTH ||
        configuration.panel_height_pixels != KCT_SLALOM_HEIGHT ||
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
        touch_configuration.screen_width_pixels != KCT_SLALOM_WIDTH ||
        touch_configuration.screen_height_pixels != KCT_SLALOM_HEIGHT)
    {
        return ESP_ERR_INVALID_STATE;
    }
    return ESP_OK;
}

/// @brief Transfer changed tiles through the composite controller's synchronous RGB565 API.
static esp_err_t kct_guition_slalom_flush(void)
{
    kct_guition_slalom_rectangle rectangle = {0};
    while(kct_guition_slalom_scene_next_dirty(&render_scene, &rectangle))
    {
        const size_t pixel_count = (size_t)(rectangle.x_end - rectangle.x_start) *
            (size_t)(rectangle.y_end - rectangle.y_start);
        if(!kct_guition_slalom_scene_render(&render_scene, &rectangle, render_pixels,
            KCT_SLALOM_BUFFER_PIXELS))
        {
            return ESP_ERR_INVALID_SIZE;
        }

        // The KCT display API uses inclusive end coordinates and host-order RGB565.
        esp_err_t result = kct_touch_display_and_mcu_development_devices_draw_rgb565(&session.touch_display,
            (uint16_t)rectangle.x_start, (uint16_t)rectangle.y_start,
            (uint16_t)(rectangle.x_end - 1), (uint16_t)(rectangle.y_end - 1),
            render_pixels, pixel_count);
        if(result != ESP_OK)
        {
            return result;
        }
        kct_guition_slalom_scene_clear_dirty(&render_scene, &rectangle);
    }
    return ESP_OK;
}

/// @brief Read only fresh reports; an absent report is not a finger release.
static esp_err_t kct_guition_slalom_poll_touch(kct_guition_slalom_contact *contacts,
    size_t *count, bool *fresh)
{
    kct_touch_controllers_point points[KCT_SLALOM_MAX_CONTACTS] = {0};
    size_t point_count = 0u;
    *count = 0;
    *fresh = false;
#ifdef KCT_TOUCH_CONTROLLERS_GT911_FRESH_REPORT_API
    // The optional core patch avoids reading the GT911 status register twice.
    esp_err_t result = kct_touch_controllers_gt911_read_fresh_points(
        &session.touch_display.touch_device, points, KCT_SLALOM_MAX_CONTACTS,
        &point_count, fresh, 10);
#else
    // Retain compatibility with the original core driver.
    const uint8_t status_register[] = {0x81u, 0x4eu};
    uint8_t status = 0u;
    esp_err_t result = i2c_master_transmit_receive(session.touch_display.touch_i2c_device_handle,
        status_register, sizeof(status_register), &status, sizeof(status), 10);
    if(result != ESP_OK || (status & 0x80u) == 0u)
    {
        return result;
    }
    result = kct_device_session_read_touch_points(&session, points,
        KCT_SLALOM_MAX_CONTACTS, &point_count);
    *fresh = result == ESP_OK;
#endif
    if(result != ESP_OK || !*fresh)
    {
        return result;
    }
    for(size_t index = 0; index < point_count && index < KCT_SLALOM_MAX_CONTACTS; ++index)
    {
        if(points[index].is_pressed)
        {
            contacts[(*count)++] = (kct_guition_slalom_contact){points[index].x_position,
                points[index].y_position, points[index].contact_identifier};
        }
    }
    return ESP_OK;
}

/// @brief Release a timer on its owner core before stopping the task.
static void release_timer(kct_timer **timer)
{
    esp_err_t result = ESP_OK;
    for(unsigned attempt = 0; *timer != NULL && attempt < 3; ++attempt)
    {
        result = kct_timer_delete(timer);
        if(result != ESP_OK)
        {
            vTaskDelay(1u);
        }
    }
    if(*timer != NULL)
    {
        // Do not free driver-owned memory after a failed deletion.
        stop_tasks("Timer cleanup", result);
    }
}

/// @brief Wait for the next absolute deadline, yielding after a missed period.
static esp_err_t wait_for_deadline(kct_timer *timer, uint64_t *deadline, uint64_t period)
{
    const uint64_t now = kct_timer_now();
    if(*deadline <= now)
    {
        // A slow I2C transfer or display update must not starve the idle task.
        *deadline = kct_timer_next_deadline(*deadline, now, period);
        vTaskDelay(1u);
    }
    const esp_err_t result = kct_timer_wait_until(timer, *deadline);
    *deadline += period;
    return result;
}

/// @brief Update touch and physics independently of display transfers.
static void kct_guition_slalom_physics_task(void *argument)
{
    (void)argument;
    kct_timer *timer = NULL;
    esp_err_t result = kct_timer_create(&timer, KCT_TIMER_GP);
    if(result != ESP_OK)
    {
        release_timer(&timer);
        if(timer == NULL && !stopping())
        {
            printf("GPTimer unavailable; using ESP Timer for movement.\n");
            result = kct_timer_create(&timer, KCT_TIMER_ESP);
        }
    }
    else
    {
        printf("Movement uses GPTimer at 200 Hz.\n");
    }
    if(result != ESP_OK)
    {
        stop_tasks("Movement timer", result);
    }

    uint64_t previous = kct_timer_now();
    uint64_t deadline = previous + touch_period_microseconds;
    esp_err_t previous_touch_result = ESP_OK;
    while(!stopping())
    {
        kct_guition_slalom_contact contacts[KCT_SLALOM_MAX_CONTACTS];
        size_t count = 0;
        bool fresh = false;
        const esp_err_t touch_result = kct_guition_slalom_poll_touch(contacts, &count, &fresh);
        const uint64_t now = kct_timer_now();
        // Advance using the previous control before applying the latest report.
        // This avoids applying a newly received turn retroactively after a slow poll.
        lock_scene();
        kct_guition_slalom_scene_advance(&scene, now - previous);
        if(touch_result != ESP_OK)
        {
            kct_guition_slalom_scene_touch_report(&scene, NULL, 0);
        }
        else if(fresh)
        {
            kct_guition_slalom_scene_touch_report(&scene, contacts, count);
        }
        unlock_scene();
        previous = now;
        if(touch_result != previous_touch_result)
        {
            if(touch_result == ESP_OK)
            {
                printf("Touch communication recovered.\n");
            }
            else
            {
                fprintf(stderr, "Touch read failed: %s\n", esp_err_to_name(touch_result));
            }
            previous_touch_result = touch_result;
        }
        result = wait_for_deadline(timer, &deadline, touch_period_microseconds);
        if(result != ESP_OK)
        {
            stop_tasks("Movement alarm", result);
        }
    }
    release_timer(&timer);
    xEventGroupSetBits(task_events, PHYSICS_DONE);
    vTaskDelete(NULL);
}

/// @brief Copy dirty tiles under the mutex, then render without blocking movement.
static void kct_guition_slalom_graphics_task(void *argument)
{
    (void)argument;
    kct_timer *timer = NULL;
    esp_err_t result = kct_timer_create(&timer, KCT_TIMER_ESP);
    if(result != ESP_OK)
    {
        stop_tasks("Graphics timer", result);
    }
    uint64_t deadline = kct_timer_now() + frame_period_microseconds;
    while(!stopping())
    {
        lock_scene();
        kct_guition_slalom_scene_snapshot(&scene, &render_scene);
        unlock_scene();
        result = kct_guition_slalom_flush();
        if(result == ESP_OK)
        {
            result = wait_for_deadline(timer, &deadline, frame_period_microseconds);
        }
        if(result != ESP_OK)
        {
            stop_tasks("Graphics", result);
        }
    }
    release_timer(&timer);
    xEventGroupSetBits(task_events, GRAPHICS_DONE);
    vTaskDelete(NULL);
}

/// @brief Generate and feed audio on the graphics core, sleeping between writes.
static void kct_guition_slalom_audio_task(void *argument)
{
    (void)argument;
    // Initialise, use and release the audio driver from the same core.
    if(!stopping())
    {
        kct_guition_slalom_audio_start();
        lock_scene();
        kct_guition_slalom_scene_set_audio_available(&scene, audio_ready);
        unlock_scene();
    }
    while(!stopping() && audio_ready)
    {
        kct_guition_slalom_play_sound();
        vTaskDelay(pdMS_TO_TICKS(5u) > 0 ? pdMS_TO_TICKS(5u) : 1u);
    }
    if(audio_ready || sound_pcm != NULL || audio.initialized)
    {
        kct_guition_slalom_audio_stop();
    }
    xEventGroupSetBits(task_events, AUDIO_DONE);
    vTaskDelete(NULL);
}

/// @brief Start the workers and wait for them before releasing shared hardware.
static esp_err_t kct_guition_slalom_run(void)
{
    // Static synchronisation objects remain valid until all tasks have exited.
    scene_lock = xSemaphoreCreateMutexStatic(&scene_lock_storage);
    task_events = xEventGroupCreateStatic(&task_events_storage);
    if(scene_lock == NULL || task_events == NULL)
    {
        return ESP_ERR_NO_MEM;
    }
    kct_guition_slalom_scene_initialize(&scene);
    scene.random_state ^= (uint32_t)kct_timer_now();
    if(scene.random_state == 0)
    {
        scene.random_state = 1;
    }
    EventBits_t expected = 0;
    if(xTaskCreatePinnedToCore(kct_guition_slalom_graphics_task, "slalom_graphics", 6144,
        NULL, 4, NULL, KCT_SLALOM_GRAPHICS_CORE) == pdPASS)
    {
        expected |= GRAPHICS_DONE;
    }
    if(expected && xTaskCreatePinnedToCore(kct_guition_slalom_physics_task, "slalom_physics", 6144,
        NULL, 6, NULL, 0) == pdPASS)
    {
        expected |= PHYSICS_DONE;
    }
    if((expected & PHYSICS_DONE) && !stopping())
    {
        if(xTaskCreatePinnedToCore(kct_guition_slalom_audio_task, "slalom_audio", 4096,
            NULL, 5, NULL, KCT_SLALOM_GRAPHICS_CORE) == pdPASS)
        {
            expected |= AUDIO_DONE;
        }
        else
        {
            fprintf(stderr, "Audio task unavailable; continuing silently.\n");
            lock_scene();
            kct_guition_slalom_scene_set_audio_available(&scene, false);
            unlock_scene();
        }
    }
    if((expected & (PHYSICS_DONE | GRAPHICS_DONE)) != (PHYSICS_DONE | GRAPHICS_DONE))
    {
        stop_tasks("Task creation", ESP_ERR_NO_MEM);
    }
    printf("After worker creation: internal free: %zu; PSRAM free: %zu\n",
        heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
        heap_caps_get_free_size(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if(expected)
    {
        xEventGroupWaitBits(task_events, expected, pdFALSE, pdTRUE, portMAX_DELAY);
    }
    return ESP_FAIL;
}

/// @brief Report any teardown errors separately from the original failure.
static void kct_guition_slalom_cleanup(void)
{
    // All audio and graphics workers have stopped.
    heap_caps_free(render_pixels);
    render_pixels = NULL;
    esp_err_t result = kct_device_session_deinitialize(&session);
    if(result != ESP_OK)
    {
        fprintf(stderr, "Device session cleanup failed: %s\n", esp_err_to_name(result));
    }
}

/// @brief Validate the profiles, start the device session and run continuously.
void app_main(void)
{
    printf("Guition JC4827W543C Slalom hardware test\n");
    esp_err_t result = kct_guition_validate_profile();
    if(result != ESP_OK)
    {
        fprintf(stderr, "FAIL: profile validation: %s\n", esp_err_to_name(result));
        return;
    }
    // The renderer uses PSRAM; the display driver owns separate DMA buffers.
    const size_t render_bytes = (size_t)KCT_SLALOM_BUFFER_PIXELS * sizeof(*render_pixels);
    printf("Before render allocation: internal free: %zu; PSRAM free: %zu\n",
        heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
        heap_caps_get_free_size(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    render_pixels = heap_caps_malloc(render_bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if(render_pixels == NULL)
    {
        fprintf(stderr, "FAIL: unable to allocate %zu bytes of PSRAM for rendering.\n", render_bytes);
        return;
    }
    printf("Render buffer: %zu bytes in PSRAM; internal free: %zu; PSRAM free: %zu\n",
        render_bytes, heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
        heap_caps_get_free_size(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    result = kct_device_session_initialize_from_build_profile(&session, false);
    if(result != ESP_OK)
    {
        fprintf(stderr, "FAIL: device session initialisation: %s\n", esp_err_to_name(result));
        kct_guition_slalom_cleanup();
        return;
    }
    uint16_t width_pixels = 0u;
    uint16_t height_pixels = 0u;
    result = kct_touch_display_and_mcu_development_devices_get_dimensions(&session.touch_display,
        &width_pixels, &height_pixels);
    if(result != ESP_OK || width_pixels != KCT_SLALOM_WIDTH || height_pixels != KCT_SLALOM_HEIGHT)
    {
        fprintf(stderr, "FAIL: unexpected display dimensions: %u x %u (%s)\n",
            (unsigned int)width_pixels, (unsigned int)height_pixels, esp_err_to_name(result));
        kct_guition_slalom_cleanup();
        return;
    }
    if(session.touch_display.detected_touch_controller != KCT_TOUCH_CONTROLLERS_CONTROLLER_GT911 ||
        session.touch_display.detected_touch_i2c_address != 0x5du ||
        session.touch_display.touch_i2c_device_handle == NULL)
    {
        fprintf(stderr, "FAIL: unexpected touch controller or address.\n");
        kct_guition_slalom_cleanup();
        return;
    }
    printf("Slalom: tap the slope to start and use the bottom slider to steer.\n");
    result = kct_guition_slalom_run();
    fprintf(stderr, "Slalom stopped: %s\n", esp_err_to_name(result));
    kct_guition_slalom_cleanup();
}

// End of file.
