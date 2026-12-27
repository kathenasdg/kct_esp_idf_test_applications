///
/// @file kct_guition_gui_scene.h
///
/// @brief Hardware-independent desktop state, GUI controls and RGB565 rendering.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum
{
    KCT_GUI_WIDTH = 480,
    KCT_GUI_HEIGHT = 272,
    KCT_GUI_TILE_WIDTH = 32,
    KCT_GUI_TILE_HEIGHT = 16,
    KCT_GUI_TILE_COLUMNS = 15,
    KCT_GUI_TILE_ROWS = 17,
    KCT_GUI_BUFFER_PIXELS = 480 * 16,
    KCT_GUI_HISTORY_LINES = 24,
    KCT_GUI_LINE_LENGTH = 72,
    KCT_GUI_CANVAS_COLUMNS = 55,
    KCT_GUI_CANVAS_ROWS = 20
};

typedef enum
{
    KCT_GUI_DESKTOP,
    KCT_GUI_CONTROLS,
    KCT_GUI_LISTS,
    KCT_GUI_CHARTS,
    KCT_GUI_TERMINAL,
    KCT_GUI_CANVAS,
    KCT_GUI_SYSTEM
} kct_guition_gui_page;

typedef struct
{
    int x_start;
    int y_start;
    int x_end;
    int y_end;
} kct_guition_gui_rectangle;

typedef struct
{
    bool dirty_tiles[KCT_GUI_TILE_ROWS][KCT_GUI_TILE_COLUMNS];
    kct_guition_gui_page page;
    bool touch_pressed;
    int drag_control;
    int touch_x;
    int touch_y;
    unsigned int touches;
    bool checked;
    bool switched;
    unsigned int radio;
    unsigned int slider;
    unsigned int spinner;
    unsigned int clicks;
    unsigned int choice;
    bool dropdown;
    bool dialog;
    unsigned int tab;
    unsigned int list_offset;
    unsigned int selected_row;
    bool chart_paused;
    bool chart_bars;
    unsigned int animation;
    unsigned int chart_tick;
    uint64_t chart_accum_microseconds;
    unsigned int palette;
    uint8_t canvas[KCT_GUI_CANVAS_ROWS][KCT_GUI_CANVAS_COLUMNS];
    char command[KCT_GUI_LINE_LENGTH];
    char history[KCT_GUI_HISTORY_LINES][KCT_GUI_LINE_LENGTH];
    unsigned int history_count;
    unsigned int history_scroll;
    uint64_t start_microseconds;
    uint64_t now_microseconds;
    uint64_t fps_start_microseconds;
    uint32_t frames_completed;
    uint32_t frames_per_second;
} kct_guition_gui_scene;

void kct_guition_gui_scene_initialize(kct_guition_gui_scene *scene, uint64_t now);

void kct_guition_gui_scene_touch(kct_guition_gui_scene *scene, bool pressed, uint16_t x, uint16_t y, uint64_t now);

bool kct_guition_gui_scene_advance(kct_guition_gui_scene *scene, uint64_t now);

void kct_guition_gui_scene_frame_completed(kct_guition_gui_scene *scene);

bool kct_guition_gui_scene_update_fps(kct_guition_gui_scene *scene, uint64_t now);

bool kct_guition_gui_scene_next_dirty(const kct_guition_gui_scene *scene, kct_guition_gui_rectangle *rectangle);

void kct_guition_gui_scene_clear_dirty(kct_guition_gui_scene *scene, const kct_guition_gui_rectangle *rectangle);

bool kct_guition_gui_scene_render(const kct_guition_gui_scene *scene, const kct_guition_gui_rectangle *rectangle,
    uint16_t *pixels, size_t pixel_capacity);

// End of file.
