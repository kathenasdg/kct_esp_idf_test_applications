///
/// @file kct_guition_graphics_benchmark_test.c
///
/// @brief Native and LVGL throughput benchmark for the Guition JC4827W543C.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <stdio.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"

#include "esp_err.h"
#include "esp_heap_caps.h"

#include "kct_device_configuration.h"
#include "kct_device_session.h"
#include "kct_lvgl_system.h"
#include "kct_timers.h"
#include "kct_guition_graphics_benchmark.h"

static kct_device_session session;
static kct_lvgl_system graphics;
static uint16_t *pixels;

/// @brief Validate the compiled profiles before touching the display GPIOs.
static esp_err_t kct_guition_graphics_benchmark_validate_profile(void)
{
    const char *expected = "guition_jc4827w543c";
    const kct_device_configuration_identity display = kct_device_configuration_get_display_identity();
    const kct_device_configuration_identity mcu = kct_device_configuration_get_mcu_board_identity();
    if(display.device_id == NULL || mcu.device_id == NULL || strcmp(display.device_id, expected) != 0 ||
        strcmp(mcu.device_id, expected) != 0)
    {
        return ESP_ERR_INVALID_STATE;
    }

    kct_display_with_mcu_devices_configuration panel = {0};
    esp_err_t error = kct_display_with_mcu_devices_get_build_configuration(&panel);
    if(error != ESP_OK)
    {
        return error;
    }
    if(panel.controller != KCT_DISPLAY_WITH_MCU_DEVICES_CONTROLLER_NV3041A ||
        panel.bus != KCT_DISPLAY_WITH_MCU_DEVICES_BUS_QSPI || panel.panel_width_pixels != KCT_BENCH_WIDTH ||
        panel.panel_height_pixels != KCT_BENCH_HEIGHT || panel.rotation != KCT_DISPLAY_WITH_MCU_DEVICES_ROTATION_ZERO)
    {
        return ESP_ERR_INVALID_STATE;
    }
    error = kct_display_with_mcu_devices_validate_configuration(&panel);
    if(error != ESP_OK)
    {
        return error;
    }

    kct_touch_controllers_build_configuration touch = {0};
    error = kct_touch_controllers_get_build_configuration(&touch);
    if(error != ESP_OK)
    {
        return error;
    }
    return touch.controller == KCT_TOUCH_CONTROLLERS_CONTROLLER_GT911 && touch.i2c_address == 0x5du &&
            touch.screen_width_pixels == KCT_BENCH_WIDTH && touch.screen_height_pixels == KCT_BENCH_HEIGHT ?
        ESP_OK :
        ESP_ERR_INVALID_STATE;
}

/// @brief Used only when the LVGL display is detached.
static esp_err_t present_native(const uint16_t *frame)
{
    return kct_display_with_mcu_devices_draw_rgb565(&session.touch_display.display_device, 0, 0, KCT_BENCH_WIDTH - 1,
        KCT_BENCH_HEIGHT - 1, frame, KCT_BENCH_PIXELS);
}

/// @brief Require a complete tap. A finger held across the results screen cannot restart a run.
static esp_err_t choose_renderer(unsigned *mode)
{
    unsigned pressed = 0;
    bool active = false;
    for(;;)
    {
        kct_touch_controllers_point points[2] = {0};
        size_t count = 0;
        bool fresh = false;
        const esp_err_t err = kct_touch_controllers_gt911_read_fresh_points(&session.touch_display.touch_device, points,
            2, &count, &fresh, 20);
        if(err != ESP_OK)
            return err;
        if(fresh)
        {
            if(count == 0)
            {
                if(pressed)
                {
                    *mode = pressed;
                    return ESP_OK;
                }
                active = false;
            }
            else
            {
                const unsigned hit = count == 1 && points[0].is_pressed ?
                    kct_bench_choose(points[0].x_position, points[0].y_position) :
                    0;
                if(!active)
                    pressed = hit;
                else if(pressed != hit)
                    pressed = 0;
                active = true;
            }
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

typedef struct
{
    uint16_t *target;
    unsigned phase, frame, fps10;
} render_job;

static QueueHandle_t jobs;
static SemaphoreHandle_t ready;
static uint16_t *spare;

/// @brief Only the owner calls LVGL, touches the display or records completions.
static void render_worker(void *unused)
{
    (void)unused;
    render_job job;
    for(;;)
    {
        if(xQueueReceive(jobs, &job, portMAX_DELAY) != pdTRUE)
            continue;
        if(!job.target)
            break;
        kct_bench_render(job.target, job.phase, job.frame, job.fps10);
        xSemaphoreGive(ready);
    }
    xSemaphoreGive(ready);
    vTaskDelete(NULL);
}

static void release_pipeline(void)
{
    if(ready)
        vSemaphoreDelete(ready);
    if(jobs)
        vQueueDelete(jobs);
    heap_caps_free(spare);
    ready = NULL;
    jobs = NULL;
    spare = NULL;
}

static void start_pipeline(void)
{
    if(configNUMBER_OF_CORES < 2)
        return;
    spare = heap_caps_aligned_alloc(64, KCT_BENCH_PIXELS * sizeof(*spare), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if(!spare)
        return;
    jobs = xQueueCreate(1, sizeof(render_job));
    ready = xSemaphoreCreateBinary();
    if(!jobs || !ready || xTaskCreatePinnedToCore(render_worker, "bench_render", 5120, NULL, 3, NULL, 1) != pdPASS)
    {
        release_pipeline();
    }
}

/// @brief Wait before reading, repainting or freeing a worker-owned frame.
static void wait_render(void)
{
    while(xSemaphoreTake(ready, portMAX_DELAY) != pdTRUE)
    {
    }
}

static void stop_pipeline(void)
{
    if(!spare)
        return;
    const render_job stop = {0};
    while(xQueueSend(jobs, &stop, portMAX_DELAY) != pdTRUE)
    {
    }
    wait_render();
}

static esp_err_t present(lv_obj_t *canvas, const uint16_t *frame)
{
    if(!canvas)
        return present_native(frame);
    lv_obj_invalidate(canvas);
    lv_refr_now(graphics.lvgl_display);
    // The final strip may still be in flight when lv_refr_now returns.
    return kct_lvgl_system_complete_flush(&graphics);
}

static esp_err_t run_test(unsigned mode, kct_bench_result *result)
{
    uint16_t *const buffers[] = {pixels, spare};
    lv_obj_t *canvas[2] = {NULL, NULL};
    if(mode == 1)
    {
        esp_err_t err = kct_lvgl_system_initialize(&graphics, &session.touch_display.display_device, NULL, 16);
        if(err != ESP_OK)
            return err;
        lv_obj_t *screen = lv_screen_active();
        if(!screen)
            return ESP_ERR_INVALID_STATE;
        lv_obj_remove_style_all(screen);
        lv_obj_set_scrollable(screen, false);
        for(unsigned i = 0; i < (spare ? 2u : 1u); ++i)
        {
            canvas[i] = lv_canvas_create(screen);
            if(!canvas[i])
                return ESP_ERR_NO_MEM;
            lv_obj_remove_style_all(canvas[i]);
            lv_canvas_set_buffer(canvas[i], buffers[i], KCT_BENCH_WIDTH, KCT_BENCH_HEIGHT, LV_COLOR_FORMAT_RGB565);
            lv_obj_set_pos(canvas[i], 0, 0);
            lv_obj_set_size(canvas[i], KCT_BENCH_WIDTH, KCT_BENCH_HEIGHT);
            lv_obj_set_hidden(canvas[i], i != 0);
        }
    }

    // One untimed warm-up. Start the measured run with an empty pipeline.
    kct_bench_render(pixels, KCT_BENCH_BLOCKS, 0, 0);
    esp_err_t err = present(canvas[0], pixels);
    if(err != ESP_OK)
        return err;
    *result = (kct_bench_result){0};
    const uint64_t start = kct_timer_now();
    uint64_t now = start, sample = start;
    unsigned fps10 = 0, recent = 0, front = 0;
    unsigned prepared_phase = KCT_BENCH_DONE;
    for(;;)
    {
        const unsigned phase = kct_bench_phase(now - start);
        const unsigned frame = result->frames[phase];
        // At a boundary discard the speculative old-phase frame and start at index zero.
        if(prepared_phase != phase)
            kct_bench_render(buffers[front], phase, frame, fps10);

        const unsigned back = front ^ 1u;
        if(spare)
        {
            if(canvas[front])
            {
                lv_obj_set_hidden(canvas[back], true);
                lv_obj_set_hidden(canvas[front], false);
            }
            const render_job next = {buffers[back], phase, frame + 1, fps10};
            if(xQueueSend(jobs, &next, portMAX_DELAY) != pdTRUE)
                return ESP_FAIL;
        }
        err = present(canvas[front], buffers[front]);
        const uint64_t finish = kct_timer_now();
        // Always drain the worker, even if the transfer failed or crossed the deadline.
        if(spare)
        {
            wait_render();
            front = back;
            prepared_phase = phase;
        }
        if(err != ESP_OK)
            return err;
        if(!kct_bench_record(result, now - start, finish - start))
            break;
        ++recent;
        now = finish;
        if(now - sample >= 500000u)
        {
            fps10 = kct_bench_rate(recent, now - sample);
            sample = now;
            recent = 0;
            vTaskDelay(1);
        }
    }
    return ESP_OK;
}

static esp_err_t benchmark(void)
{
    kct_bench_result stats = {0};
    unsigned mode = 0;
    for(;;)
    {
        kct_bench_menu(pixels, mode ? &stats : NULL, mode);
        esp_err_t err = present_native(pixels);
        if(err != ESP_OK)
            return err;
        err = choose_renderer(&mode);
        if(err != ESP_OK)
            return err;
        err = run_test(mode, &stats);
        if(err != ESP_OK)
            return err;
        if(graphics.initialized)
        {
            err = kct_lvgl_system_deinitialize(&graphics);
            if(err != ESP_OK)
                return err;
        }

        unsigned frames = 0;
        uint64_t elapsed = 0;
        for(int i = 0; i < 3; ++i)
        {
            frames += stats.frames[i];
            elapsed += stats.elapsed[i];
        }
        const unsigned avg = kct_bench_rate(frames, elapsed);
        printf("%s: blocks %u, lines %u, shapes %u, %llu us, average %u.%u FPS.\n", mode == 1 ? "LVGL" : "Non-LVGL",
            stats.frames[0], stats.frames[1], stats.frames[2], (unsigned long long)elapsed, avg / 10, avg % 10);
    }
}

void app_main(void)
{
    esp_err_t err = kct_guition_graphics_benchmark_validate_profile();
    if(err == ESP_OK)
        err = kct_device_session_initialize_from_build_profile(&session, false);
    if(err == ESP_OK &&
        (session.touch_display.detected_touch_controller != KCT_TOUCH_CONTROLLERS_CONTROLLER_GT911 ||
            session.touch_display.detected_touch_i2c_address != 0x5du ||
            !session.touch_display.touch_i2c_device_handle))
        err = ESP_ERR_INVALID_STATE;
    if(err == ESP_OK)
    {
        const esp_err_t fast =
            kct_display_with_mcu_devices_set_fast_qspi_transfers(&session.touch_display.display_device, true);
        if(fast == ESP_ERR_NO_MEM)
            fputs("Using low-memory QSPI transfers.\n", stderr);
        else if(fast != ESP_OK)
            err = fast;
    }
    if(err == ESP_OK)
    {
        pixels = heap_caps_aligned_alloc(64, KCT_BENCH_PIXELS * sizeof(*pixels), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if(!pixels)
            err = ESP_ERR_NO_MEM;
        else
        {
            start_pipeline();
            puts(spare ? "Dual-core rendering" : "Single-buffer rendering");
            err = benchmark();
        }
    }
    fprintf(stderr, "Graphics benchmark stopped: %s\n", esp_err_to_name(err));
    stop_pipeline();
    if(graphics.initialized && kct_lvgl_system_deinitialize(&graphics) != ESP_OK)
    {
        fputs("LVGL cleanup failed. Retaining the borrowed frame.\n", stderr);
        return;
    }
    release_pipeline();
    heap_caps_free(pixels);
    pixels = NULL;
    if(kct_device_session_deinitialize(&session) != ESP_OK)
        fputs("Device cleanup failed.\n", stderr);
}

// End of file.
