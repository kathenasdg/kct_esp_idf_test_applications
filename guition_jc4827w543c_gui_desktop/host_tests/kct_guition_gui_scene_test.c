///
/// @file kct_guition_gui_scene_test.c
///
/// @brief Native regression tests for desktop widgets, terminal and rendering.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kct_guition_gui_scene.h"

static uint16_t incremental_pixels[KCT_GUI_WIDTH * KCT_GUI_HEIGHT];
static uint16_t reference_pixels[KCT_GUI_WIDTH * KCT_GUI_HEIGHT];
static uint16_t tile_pixels[KCT_GUI_BUFFER_PIXELS];

static void kct_unit_test_check(bool condition, const char *description)
{
    if(!condition)
    {
        fprintf(stderr, "FAIL: %s\n", description);
        exit(EXIT_FAILURE);
    }
}

/// @brief Compare every transmitted dirty tile against a fresh full-screen render.
static void kct_guition_gui_check_render(kct_guition_gui_scene *scene)
{
    kct_guition_gui_rectangle rectangle = {0};
    unsigned int rectangles = 0u;
    while(kct_guition_gui_scene_next_dirty(scene, &rectangle))
    {
        kct_unit_test_check(++rectangles <= KCT_GUI_TILE_ROWS * KCT_GUI_TILE_COLUMNS, "dirty queue terminates");
        kct_unit_test_check(kct_guition_gui_scene_render(scene, &rectangle, tile_pixels, KCT_GUI_BUFFER_PIXELS),
            "render tile");
        const size_t width = (size_t)(rectangle.x_end - rectangle.x_start);

        for(int y = rectangle.y_start; y < rectangle.y_end; y++)
        {
            memcpy(&incremental_pixels[y * KCT_GUI_WIDTH + rectangle.x_start],
                &tile_pixels[(size_t)(y - rectangle.y_start) * width], width * sizeof(uint16_t));
        }
        kct_guition_gui_scene_clear_dirty(scene, &rectangle);
    }

    const kct_guition_gui_rectangle full = {0, 0, KCT_GUI_WIDTH, KCT_GUI_HEIGHT};
    kct_unit_test_check(kct_guition_gui_scene_render(scene, &full, reference_pixels,
                            sizeof(reference_pixels) / sizeof(reference_pixels[0])),
        "render reference");
    for(size_t i = 0u; i < sizeof(reference_pixels) / sizeof(reference_pixels[0]); i++)
    {
        if(incremental_pixels[i] != reference_pixels[i])
        {
            fprintf(stderr, "Pixel mismatch at (%zu,%zu), page %d\n", i % KCT_GUI_WIDTH, i / KCT_GUI_WIDTH,
                (int)scene->page);
            exit(EXIT_FAILURE);
        }
    }
}

static uint64_t now = 123456u;

static void tap(kct_guition_gui_scene *scene, uint16_t x, uint16_t y)
{
    now += 20000u;
    kct_guition_gui_scene_touch(scene, true, x, y, now);
    kct_guition_gui_check_render(scene);
    now += 20000u;
    kct_guition_gui_scene_touch(scene, false, x, y, now);
    kct_guition_gui_check_render(scene);
}

static void go_home(kct_guition_gui_scene *scene)
{
    tap(scene, 40, 16);
    kct_unit_test_check(scene->page == KCT_GUI_DESKTOP, "home navigation");
}

/// @brief Exercise buttons, toggles, drag, selection, modal and linked progress.
static void test_controls(kct_guition_gui_scene *scene)
{
    tap(scene, 240, 64);
    kct_unit_test_check(scene->page == KCT_GUI_CONTROLS, "open controls");
    tap(scene, 100, 60);
    kct_unit_test_check(scene->clicks == 1u, "button increments");
    tap(scene, 24, 98);
    tap(scene, 145, 98);
    tap(scene, 386, 60);
    kct_unit_test_check(scene->checked && scene->switched && scene->radio == 1u, "check switch radio");
    now += 20000u;
    kct_guition_gui_scene_touch(scene, true, 34, 167, now);
    kct_guition_gui_check_render(scene);
    now += 20000u;
    kct_guition_gui_scene_touch(scene, true, 210, 167, now);
    kct_guition_gui_check_render(scene);
    kct_unit_test_check(scene->slider == 100u, "drag slider to maximum");
    now += 20000u;
    kct_guition_gui_scene_touch(scene, false, 210, 167, now);
    tap(scene, 190, 216);
    kct_unit_test_check(scene->spinner == 1u, "spinbox plus");
    tap(scene, 40, 216);
    tap(scene, 40, 216);
    kct_unit_test_check(scene->spinner == 0u, "spinbox clamps at zero");
    tap(scene, 340, 100);
    kct_unit_test_check(scene->dropdown, "open dropdown");
    tap(scene, 340, 193);
    kct_unit_test_check(scene->choice == 2u && !scene->dropdown, "select dropdown");
    tap(scene, 340, 217);
    kct_unit_test_check(scene->dialog, "open dialog");
    tap(scene, 300, 172);
    kct_unit_test_check(!scene->dialog && scene->clicks == 1u, "dialog cancel");
    tap(scene, 340, 217);
    tap(scene, 175, 172);
    kct_unit_test_check(!scene->dialog && scene->clicks == 0u, "dialog confirm");
    go_home(scene);
}

static void test_lists_charts(kct_guition_gui_scene *scene)
{
    tap(scene, 306, 102);
    kct_unit_test_check(scene->page == KCT_GUI_LISTS, "open lists");
    for(unsigned int i = 0u; i < 10u; i++)
        tap(scene, 445, 210);
    kct_unit_test_check(scene->list_offset == 7u, "list maximum");
    tap(scene, 100, 215);
    kct_unit_test_check(scene->selected_row == 11u, "select last row");
    tap(scene, 445, 100);
    kct_unit_test_check(scene->list_offset == 6u, "scroll up");
    tap(scene, 340, 54);
    kct_unit_test_check(scene->tab == 1u, "table tab");
    tap(scene, 120, 220);
    kct_unit_test_check(scene->selected_row == 3u, "table row selected");
    go_home(scene);
    tap(scene, 306, 178);
    kct_unit_test_check(scene->page == KCT_GUI_CHARTS, "open charts");
    unsigned int previous = scene->chart_tick;
    now += 500000u;
    kct_guition_gui_scene_advance(scene, now);
    kct_guition_gui_check_render(scene);
    kct_unit_test_check(scene->chart_tick != previous, "timer animates chart");
    tap(scene, 120, 224);
    previous = scene->chart_tick;
    now += 1000000u;
    kct_guition_gui_scene_advance(scene, now);
    kct_guition_gui_check_render(scene);
    kct_unit_test_check(scene->chart_paused && scene->chart_tick == previous, "chart pause");
    tap(scene, 340, 224);
    kct_unit_test_check(scene->chart_bars, "chart mode toggles");
    tap(scene, 120, 224);
    go_home(scene);
}

/// @brief Type through the same keyboard hit targets used by hardware.
static void type_text(kct_guition_gui_scene *scene, const char *text)
{
    const char *const rows[] = {"1234567890", "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM"};
    const int left[] = {8, 8, 30, 74};
    for(size_t i = 0u; text[i] != '\0'; i++)
    {
        if(text[i] == ' ')
        {
            tap(scene, 150, 235);
            continue;
        }

        bool found = false;
        for(unsigned int row = 0u; row < 4u; row++)
        {
            const char *key = strchr(rows[row], text[i]);
            if(key != NULL)
            {
                tap(scene, (uint16_t)(left[row] + (key - rows[row]) * 46 + 20), (uint16_t)(126 + row * 24 + 10));
                found = true;
                break;
            }
        }
        kct_unit_test_check(found, "key present");
    }
}

static void test_terminal(kct_guition_gui_scene *scene)
{
    tap(scene, 240, 216);
    kct_unit_test_check(scene->page == KCT_GUI_TERMINAL, "open terminal");
    type_text(scene, "ADD 12 34");
    tap(scene, 280, 235);
    kct_unit_test_check(strcmp(scene->history[scene->history_count - 1u], "RESULT 46") == 0, "terminal arithmetic");
    type_text(scene, "ECHO TESTX");
    tap(scene, 40, 235);
    tap(scene, 280, 235);
    kct_unit_test_check(strcmp(scene->history[scene->history_count - 1u], "TEST") == 0, "echo and backspace");
    tap(scene, 380, 235);
    kct_unit_test_check(strstr(scene->history[scene->history_count - 1u], "ADD") != NULL, "help shortcut");
    type_text(scene, "UPTIME");
    tap(scene, 280, 235);
    kct_unit_test_check(strncmp(scene->history[scene->history_count - 1u], "UPTIME ", 7u) == 0, "uptime command");
    type_text(scene, "FPS");
    tap(scene, 280, 235);
    kct_unit_test_check(strncmp(scene->history[scene->history_count - 1u], "RENDERED FPS", 12u) == 0, "fps command");
    tap(scene, 460, 50);
    kct_unit_test_check(scene->history_scroll > 0u, "history scroll");
    tap(scene, 460, 85);
    kct_unit_test_check(scene->history_scroll == 0u, "history scroll down");
    type_text(scene, "BOGUS");
    tap(scene, 280, 235);
    kct_unit_test_check(strncmp(scene->history[scene->history_count - 1u], "UNKNOWN", 7u) == 0, "unknown rejected");
    for(unsigned int i = 0u; i < 10u; i++)
        tap(scene, 380, 235);
    kct_unit_test_check(scene->history_count == KCT_GUI_HISTORY_LINES, "history bounded");
    tap(scene, 450, 235);
    kct_unit_test_check(scene->history_count == 0u, "clear history");
    type_text(scene, "HOME");
    tap(scene, 280, 235);
    kct_unit_test_check(scene->page == KCT_GUI_DESKTOP, "terminal home command");
}

static void test_canvas_system(kct_guition_gui_scene *scene)
{
    tap(scene, 174, 178);
    kct_unit_test_check(scene->page == KCT_GUI_CANVAS, "open canvas");
    tap(scene, 140, 229);
    now += 20000u;
    kct_guition_gui_scene_touch(scene, true, 16, 48, now);
    kct_guition_gui_check_render(scene);
    now += 20000u;
    kct_guition_gui_scene_touch(scene, true, 88, 48, now);
    kct_guition_gui_check_render(scene);
    for(unsigned int i = 0u; i < 10u; i++)
        kct_unit_test_check(scene->canvas[0][i] == 2u, "continuous drawing");
    now += 20000u;
    kct_guition_gui_scene_touch(scene, false, 88, 48, now);
    tap(scene, 380, 230);
    kct_unit_test_check(scene->canvas[0][0] == 0u && scene->canvas[0][9] == 0u, "clear canvas");
    go_home(scene);
    tap(scene, 174, 102);
    kct_unit_test_check(scene->page == KCT_GUI_SYSTEM, "open system");
    tap(scene, 240, 217);
    kct_unit_test_check(scene->touches == 0u, "reset touch count");
    now += 1234567u;
    kct_guition_gui_scene_advance(scene, now);
    kct_guition_gui_check_render(scene);
    go_home(scene);
}

int main(void)
{
    kct_guition_gui_scene scene;
    kct_guition_gui_scene_initialize(&scene, now);
    kct_guition_gui_check_render(&scene);
    test_controls(&scene);
    test_lists_charts(&scene);
    test_terminal(&scene);
    test_canvas_system(&scene);

    for(unsigned int i = 0u; i < 40u; i++)
    {
        now += 50000u;
        kct_guition_gui_scene_advance(&scene, now);
        kct_guition_gui_check_render(&scene);
    }

    scene.fps_start_microseconds = now;
    for(unsigned int i = 0u; i < 60u; i++)
        kct_guition_gui_scene_frame_completed(&scene);
    kct_unit_test_check(kct_guition_gui_scene_update_fps(&scene, now + 1000000u) && scene.frames_per_second == 60u,
        "FPS calculation");
    kct_guition_gui_check_render(&scene);
    const kct_guition_gui_rectangle invalid = {-1, 0, 4, 4};
    kct_unit_test_check(!kct_guition_gui_scene_render(&scene, &invalid, tile_pixels, KCT_GUI_BUFFER_PIXELS),
        "reject out of bounds rectangle");
    printf("PASS: desktop, controls, lists, charts, terminal, canvas, system, render and FPS.\n");

    return EXIT_SUCCESS;
}

// End of file.
