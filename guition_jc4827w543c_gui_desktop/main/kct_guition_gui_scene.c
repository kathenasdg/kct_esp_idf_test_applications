///
/// @file kct_guition_gui_scene.c
///
/// @brief Black and gold desktop, widget gallery and local command terminal.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kct_guition_gui_scene.h"

static const kct_guition_gui_rectangle fps_rectangle = {368, 0, 480, 32};
static const kct_guition_gui_rectangle content_rectangle = {0, 32, 480, 248};
static const uint16_t gold = 0xe5a6u;
static const uint16_t pale_gold = 0xff19u;
static const uint16_t black = 0x0000u;
static const uint16_t surface = 0x1082u;
static const uint16_t muted = 0x9c71u;
static const uint16_t dark_gold = 0x6304u;

/// @brief Mark all tiles touched by an inclusive sprite or half-open UI rectangle.
static void kct_guition_gui_mark(kct_guition_gui_scene *scene, kct_guition_gui_rectangle rectangle)
{
    if(rectangle.x_start < 0)
    {
        rectangle.x_start = 0;
    }

    if(rectangle.y_start < 0)
    {
        rectangle.y_start = 0;
    }

    if(rectangle.x_end > KCT_GUI_WIDTH)
    {
        rectangle.x_end = KCT_GUI_WIDTH;
    }

    if(rectangle.y_end > KCT_GUI_HEIGHT)
    {
        rectangle.y_end = KCT_GUI_HEIGHT;
    }

    if(rectangle.x_start >= rectangle.x_end || rectangle.y_start >= rectangle.y_end)
    {
        return;
    }

    for(int y = rectangle.y_start / KCT_GUI_TILE_HEIGHT; y <= (rectangle.y_end - 1) / KCT_GUI_TILE_HEIGHT; y++)
    {
        for(int x = rectangle.x_start / KCT_GUI_TILE_WIDTH; x <= (rectangle.x_end - 1) / KCT_GUI_TILE_WIDTH; x++)
        {
            scene->dirty_tiles[y][x] = true;
        }
    }
}

/// @brief Count a frame only after all of its dirty rectangles were transmitted.
void kct_guition_gui_scene_frame_completed(kct_guition_gui_scene *scene)
{
    if(scene->frames_completed < UINT32_MAX)
    {
        scene->frames_completed++;
    }
}

/// @brief Calculate the frame rate using completed frames and elapsed time in microseconds.
bool kct_guition_gui_scene_update_fps(kct_guition_gui_scene *scene, uint64_t now_microseconds)
{
    if(now_microseconds < scene->fps_start_microseconds)
    {
        scene->fps_start_microseconds = now_microseconds;
        scene->frames_completed = 0u;
        scene->frames_per_second = 0u;
        kct_guition_gui_mark(scene, fps_rectangle);
        return true;
    }

    const uint64_t elapsed = now_microseconds - scene->fps_start_microseconds;
    if(elapsed < 1000000u)
    {
        return false;
    }

    const uint32_t fps = (uint32_t)(((uint64_t)scene->frames_completed * 1000000u) / elapsed);
    if(fps != scene->frames_per_second)
    {
        scene->frames_per_second = fps;
        kct_guition_gui_mark(scene, fps_rectangle);
    }

    scene->frames_completed = 0u;
    scene->fps_start_microseconds = now_microseconds;
    return true;
}

/// @brief Combine adjacent changed tiles into one packed horizontal transfer.
bool kct_guition_gui_scene_next_dirty(const kct_guition_gui_scene *scene, kct_guition_gui_rectangle *rectangle)
{
    for(int y = 0; y < KCT_GUI_TILE_ROWS; y++)
    {
        for(int x = 0; x < KCT_GUI_TILE_COLUMNS; x++)
        {
            if(scene->dirty_tiles[y][x])
            {
                int end = x + 1;
                while(end < KCT_GUI_TILE_COLUMNS && scene->dirty_tiles[y][end])
                {
                    end++;
                }

                *rectangle = (kct_guition_gui_rectangle)
                {
                    x * KCT_GUI_TILE_WIDTH,
                    y * KCT_GUI_TILE_HEIGHT,
                    end * KCT_GUI_TILE_WIDTH,
                    (y + 1) * KCT_GUI_TILE_HEIGHT
                };

                return true;
            }
        }
    }

    return false;
}

/// @brief Acknowledge only a rectangle that was successfully transmitted.
void kct_guition_gui_scene_clear_dirty(kct_guition_gui_scene *scene, const kct_guition_gui_rectangle *rectangle)
{
    for(int y = rectangle->y_start / KCT_GUI_TILE_HEIGHT; y < rectangle->y_end / KCT_GUI_TILE_HEIGHT; y++)
    {
        for(int x = rectangle->x_start / KCT_GUI_TILE_WIDTH; x < rectangle->x_end / KCT_GUI_TILE_WIDTH; x++)
        {
            scene->dirty_tiles[y][x] = false;
        }
    }
}

/// @brief Put one pixel into a tightly packed and clipped tile buffer.
static void kct_guition_gui_pixel(const kct_guition_gui_rectangle *clip, uint16_t *pixels, int x, int y,
    uint16_t colour)
{
    if(x >= clip->x_start && x < clip->x_end && y >= clip->y_start && y < clip->y_end)
    {
        const size_t width = (size_t)(clip->x_end - clip->x_start);
        pixels[(size_t)(y - clip->y_start) * width + (size_t)(x - clip->x_start)] = colour;
    }
}

/// @brief Fill the intersection of a rectangle and the render tile.
static void kct_guition_gui_fill(const kct_guition_gui_rectangle *clip, uint16_t *pixels,
    kct_guition_gui_rectangle rectangle, uint16_t colour)
{
    const int x_start = rectangle.x_start > clip->x_start ? rectangle.x_start : clip->x_start;
    const int y_start = rectangle.y_start > clip->y_start ? rectangle.y_start : clip->y_start;
    const int x_end = rectangle.x_end < clip->x_end ? rectangle.x_end : clip->x_end;
    const int y_end = rectangle.y_end < clip->y_end ? rectangle.y_end : clip->y_end;
    const size_t width = (size_t)(clip->x_end - clip->x_start);
    for(int y = y_start; y < y_end; y++)
    {
        for(int x = x_start; x < x_end; x++)
        {
            pixels[(size_t)(y - clip->y_start) * width + (size_t)(x - clip->x_start)] = colour;
        }
    }
}

/// @brief Draw a bordered control or counter panel above the play area.
static void kct_guition_gui_panel(const kct_guition_gui_rectangle *clip, uint16_t *pixels,
    kct_guition_gui_rectangle rectangle, uint16_t colour)
{
    kct_guition_gui_fill(clip, pixels, rectangle, gold);
    rectangle.x_start += 2;
    rectangle.y_start += 2;
    rectangle.x_end -= 2;
    rectangle.y_end -= 2;
    kct_guition_gui_fill(clip, pixels, rectangle, colour);
}

/// @brief Compact uppercase 5 x 7 font; no external graphics dependencies.
static const uint8_t *kct_guition_gui_glyph(char character)
{
    static const uint8_t digits[10][7] =
    {
        {14,17,19,21,25,17,14}, {4,12,4,4,4,4,14}, {14,17,1,2,4,8,31},
        {30,1,1,14,1,1,30}, {2,6,10,18,31,2,2}, {31,16,16,30,1,1,30},
        {14,16,16,30,17,17,14}, {31,1,2,4,8,8,8}, {14,17,17,14,17,17,14},
        {14,17,17,15,1,1,14}
    };

    static const uint8_t letters[26][7] =
    {
        {14,17,17,31,17,17,17}, {30,17,17,30,17,17,30}, {14,17,16,16,16,17,14},
        {30,17,17,17,17,17,30}, {31,16,16,30,16,16,31}, {31,16,16,30,16,16,16},
        {14,17,16,23,17,17,15}, {17,17,17,31,17,17,17}, {14,4,4,4,4,4,14},
        {7,2,2,2,2,18,12}, {17,18,20,24,20,18,17}, {16,16,16,16,16,16,31},
        {17,27,21,21,17,17,17}, {17,25,21,19,17,17,17}, {14,17,17,17,17,17,14},
        {30,17,17,30,16,16,16}, {14,17,17,17,21,18,13}, {30,17,17,30,20,18,17},
        {15,16,16,14,1,1,30}, {31,4,4,4,4,4,4}, {17,17,17,17,17,17,14},
        {17,17,17,17,17,10,4}, {17,17,17,21,21,21,10}, {17,17,10,4,10,17,17},
        {17,17,10,4,4,4,4}, {31,1,2,4,8,16,31}
    };

    static const uint8_t blank[7] = {0};
    static const uint8_t colon[7] = {0, 0, 4, 0, 4, 0, 0};
    static const uint8_t percent[7] = {17, 2, 4, 4, 8, 16, 17};
    static const uint8_t bang[7] = {4, 4, 4, 4, 4, 0, 4};
    static const uint8_t dash[7] = {0, 0, 0, 31, 0, 0, 0};
    static const uint8_t dot[7] = {0, 0, 0, 0, 0, 12, 12};
    static const uint8_t greater[7] = {16, 8, 4, 2, 4, 8, 16};
    static const uint8_t slash[7] = {1, 2, 2, 4, 8, 8, 16};
    static const uint8_t plus[7] = {0, 4, 4, 31, 4, 4, 0};
    static const uint8_t equal[7] = {0, 0, 31, 0, 31, 0, 0};
    static const uint8_t question[7] = {14, 17, 1, 2, 4, 0, 4};

    if(character >= 'a' && character <= 'z')
    {
        character = (char)(character - 'a' + 'A');
    }

    if(character >= '0' && character <= '9')
    {
        return digits[character - '0'];
    }

    if(character >= 'A' && character <= 'Z')
    {
        return letters[character - 'A'];
    }

    switch(character)
    {
        case ':':
            return colon;
        case '%':
            return percent;
        case '!':
            return bang;
        case '-':
            return dash;
        case '.':
            return dot;
        case '>':
            return greater;
        case '/':
            return slash;
        case '+':
            return plus;
        case '=':
            return equal;
        case '?':
            return question;
        default:
            return blank;
    }
}

static void kct_guition_gui_text(const kct_guition_gui_rectangle *clip, uint16_t *pixels, int x, int y,
    const char *text, int scale, uint16_t colour)
{
    for(size_t index = 0u; text[index] != '\0'; index++, x += 6 * scale)
    {
        const uint8_t *glyph = kct_guition_gui_glyph(text[index]);
        for(int row = 0; row < 7; row++)
        {
            for(int column = 0; column < 5; column++)
            {
                if((glyph[row] & (1u << (4 - column))) != 0u)
                {
                    const int left = x + column * scale;
                    const int top = y + row * scale;
                    kct_guition_gui_fill(clip, pixels,
                        (kct_guition_gui_rectangle){left, top, left + scale, top + scale}, colour);
                }
            }
        }
    }
}

/// @brief Draw a filled circle clipped to the current transfer rectangle.
static void kct_guition_gui_circle(const kct_guition_gui_rectangle *clip, uint16_t *pixels, int x, int y, int radius,
    uint16_t colour)
{
    const int first_row = clip->y_start - y > -radius ? clip->y_start - y : -radius;
    const int last_row = clip->y_end - y - 1 < radius ? clip->y_end - y - 1 : radius;
    const int first_column = clip->x_start - x > -radius ? clip->x_start - x : -radius;
    const int last_column = clip->x_end - x - 1 < radius ? clip->x_end - x - 1 : radius;
    for(int row = first_row; row <= last_row; row++)
    {
        for(int column = first_column; column <= last_column; column++)
        {
            if(column * column + row * row <= radius * radius)
            {
                kct_guition_gui_pixel(clip, pixels, x + column, y + row, colour);
            }
        }
    }
}

/// @brief Bresenham line for the aim ray and stall details.
static void kct_guition_gui_line(const kct_guition_gui_rectangle *clip, uint16_t *pixels, int x, int y, int end_x,
    int end_y, uint16_t colour)
{
    const int dx = abs(end_x - x);
    const int dy = -abs(end_y - y);
    const int sx = x < end_x ? 1 : -1;
    const int sy = y < end_y ? 1 : -1;
    int error = dx + dy;
    for(;;)
    {
        kct_guition_gui_pixel(clip, pixels, x, y, colour);
        if(x == end_x && y == end_y)
        {
            break;
        }

        const int twice = 2 * error;
        if(twice >= dy)
        {
            error += dy;
            x += sx;
        }

        if(twice <= dx)
        {
            error += dx;
            y += sy;
        }
    }
}

/// @brief Return true for a point within a half-open control rectangle.
static bool kct_guition_gui_inside(int x, int y, int left, int top, int right, int bottom)
{
    return x >= left && x < right && y >= top && y < bottom;
}

static const int menu_x[6] = {240, 306, 306, 240, 174, 174};
static const int menu_y[6] = {64, 102, 178, 216, 178, 102};
static const char *const page_names[] = {"DESKTOP", "CONTROLS", "LISTS", "CHARTS", "TERMINAL", "CANVAS", "SYSTEM"};
static const char *const list_names[] =
    {"DISPLAY", "TOUCH", "TIMER", "BUTTON", "SLIDER", "SWITCH", "CHECKBOX", "RADIO", "DIALOG", "CHART", "CANVAS",
        "TERMINAL"};
static const char *const choices[] = {"GOLD", "AMBER", "WHITE"};
static const uint16_t palette_colours[] = {0x0000u, 0xe5a6u, 0xff19u, 0xffffu, 0xfd20u};

static void kct_guition_gui_mark_content(kct_guition_gui_scene *scene)
{
    kct_guition_gui_mark(scene, content_rectangle);
}

static void kct_guition_gui_open(kct_guition_gui_scene *scene, kct_guition_gui_page page)
{
    scene->page = page;
    scene->dropdown = false;
    scene->dialog = false;
    scene->drag_control = 0;
    kct_guition_gui_mark(scene, (kct_guition_gui_rectangle){0, 0, 480, 272});
}

/// @brief Append a bounded line to the terminal's rolling history.
static void kct_guition_gui_log(kct_guition_gui_scene *scene, const char *line)
{
    if(scene->history_count == KCT_GUI_HISTORY_LINES)
    {
        memmove(scene->history[0], scene->history[1], sizeof(scene->history) - sizeof(scene->history[0]));
        scene->history_count--;
    }
    snprintf(scene->history[scene->history_count++], KCT_GUI_LINE_LENGTH, "%s", line);
    scene->history_scroll = 0u;
}

/// @brief Dispatch a small allowlisted command set; never execute arbitrary shell code.
static void kct_guition_gui_execute(kct_guition_gui_scene *scene)
{
    char reply[KCT_GUI_LINE_LENGTH];
    snprintf(reply, sizeof(reply), "> %.69s", scene->command);
    kct_guition_gui_log(scene, reply);
    const char *command = scene->command;
    if(strcmp(command, "HELP") == 0)
    {
        kct_guition_gui_log(scene, "HELP CLEAR UPTIME FPS STATUS ABOUT HOME");
        kct_guition_gui_log(scene, "ECHO TEXT / ADD 12 34");
    }
    else if(strcmp(command, "CLEAR") == 0)
    {
        scene->history_count = 0u;
    }
    else if(strcmp(command, "UPTIME") == 0)
    {
        snprintf(reply, sizeof(reply), "UPTIME %llu S",
            (unsigned long long)((scene->now_microseconds - scene->start_microseconds) / 1000000u));
        kct_guition_gui_log(scene, reply);
    }
    else if(strcmp(command, "FPS") == 0)
    {
        snprintf(reply, sizeof(reply), "RENDERED FPS %u", (unsigned int)scene->frames_per_second);
        kct_guition_gui_log(scene, reply);
    }
    else if(strcmp(command, "STATUS") == 0)
    {
        snprintf(reply, sizeof(reply), "TOUCHES %u / SLIDER %u / CLICKS %u", scene->touches, scene->slider,
            scene->clicks);
        kct_guition_gui_log(scene, reply);
    }
    else if(strcmp(command, "ABOUT") == 0)
    {
        kct_guition_gui_log(scene, "GUITION JC4827W543C / ESP32-S3");
        kct_guition_gui_log(scene, "NV3041A / GT911 / KCT NATIVE GUI");
    }
    else if(strcmp(command, "HOME") == 0)
    {
        kct_guition_gui_open(scene, KCT_GUI_DESKTOP);
    }
    else if(strncmp(command, "ECHO ", 5u) == 0)
    {
        kct_guition_gui_log(scene, command + 5);
    }
    else if(strncmp(command, "ADD ", 4u) == 0)
    {
        // Limit each operand to six decimal digits before summing.
        int first = 0;
        int second = 0;
        char extra = '\0';
        if(sscanf(command + 4, "%6d %6d %c", &first, &second, &extra) == 2)
        {
            snprintf(reply, sizeof(reply), "RESULT %d", first + second);
            kct_guition_gui_log(scene, reply);
        }
        else
        {
            kct_guition_gui_log(scene, "USAGE ADD 12 34");
        }
    }
    else if(command[0] != '\0')
    {
        kct_guition_gui_log(scene, "UNKNOWN COMMAND. TYPE HELP.");
    }
    scene->command[0] = '\0';
}

static const char *const keyboard_rows[] = {"1234567890", "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM"};
static const int keyboard_left[] = {8, 8, 30, 74};

static void kct_guition_gui_terminal_touch(kct_guition_gui_scene *scene, int x, int y)
{
    if(y >= 126 && y < 222)
    {
        const int row = (y - 126) / 24;
        const int column = (x - keyboard_left[row]) / 46;
        if(x >= keyboard_left[row] && column >= 0 && (size_t)column < strlen(keyboard_rows[row]) &&
            (x - keyboard_left[row]) % 46 < 44)
        {
            const size_t length = strlen(scene->command);
            if(length + 1u < sizeof(scene->command))
            {
                scene->command[length] = keyboard_rows[row][column];
                scene->command[length + 1u] = '\0';
            }
        }
    }
    else if(y >= 222 && y < 248)
    {
        const size_t length = strlen(scene->command);
        if(x < 80)
        {
            if(length > 0u)
                scene->command[length - 1u] = '\0';
        }
        else if(x < 226)
        {
            if(length + 1u < sizeof(scene->command))
            {
                scene->command[length] = ' ';
                scene->command[length + 1u] = '\0';
            }
        }
        else if(x < 346)
        {
            kct_guition_gui_execute(scene);
        }
        else if(x < 413)
        {
            snprintf(scene->command, sizeof(scene->command), "HELP");
            kct_guition_gui_execute(scene);
        }
        else
        {
            snprintf(scene->command, sizeof(scene->command), "CLEAR");
            kct_guition_gui_execute(scene);
        }
    }
    else if(x >= 442 && y >= 34 && y < 107)
    {
        if(y < 70 && scene->history_scroll + 5u < scene->history_count)
        {
            scene->history_scroll++;
        }
        else if(y >= 70 && scene->history_scroll > 0u)
        {
            scene->history_scroll--;
        }
    }
    kct_guition_gui_mark_content(scene);
}

/// @brief Draw a cell-based line between samples to avoid gaps during a drag.
static void kct_guition_gui_draw_canvas(kct_guition_gui_scene *scene, int x, int y, bool continuation)
{
    if(!kct_guition_gui_inside(x, y, 12, 44, 452, 204))
        return;
    int column = (x - 12) / 8;
    int row = (y - 44) / 8;
    int previous_column = column;
    int previous_row = row;

    if(continuation && kct_guition_gui_inside(scene->touch_x, scene->touch_y, 12, 44, 452, 204))
    {
        previous_column = (scene->touch_x - 12) / 8;
        previous_row = (scene->touch_y - 44) / 8;
    }

    int dx = abs(column - previous_column);
    int dy = -abs(row - previous_row);
    int sx = previous_column < column ? 1 : -1;
    int sy = previous_row < row ? 1 : -1;
    int error = dx + dy;
    for(;;)
    {
        scene->canvas[previous_row][previous_column] = (uint8_t)scene->palette;
        kct_guition_gui_mark(scene,
            (kct_guition_gui_rectangle)
            {
                12 + previous_column * 8, 44 + previous_row * 8, 20 + previous_column * 8, 52 + previous_row * 8
            });
        if(previous_column == column && previous_row == row)
        {
            break;
        }

        const int twice = error * 2;
        if(twice >= dy)
        {
            error += dy;
            previous_column += sx;
        }

        if(twice <= dx)
        {
            error += dx;
            previous_row += sy;
        }
    }
}

static void kct_guition_gui_set_slider(kct_guition_gui_scene *scene, int x)
{
    if(x < 34)
    {
        x = 34;
    }

    if(x > 210)
    {
        x = 210;
    }

    scene->slider = (unsigned int)((x - 34) * 100 / 176);
    kct_guition_gui_mark(scene, (kct_guition_gui_rectangle){12, 128, 468, 185});
}

/// @brief Initialise independent page state and mark the first complete desktop frame.
void kct_guition_gui_scene_initialize(kct_guition_gui_scene *scene, uint64_t now)
{
    memset(scene, 0, sizeof(*scene));
    scene->start_microseconds = now;
    scene->now_microseconds = now;
    scene->fps_start_microseconds = now;
    scene->slider = 50u;
    scene->palette = 1u;
    scene->selected_row = 0u;
    kct_guition_gui_log(scene, "KCT LOCAL TERMINAL - TYPE HELP");
    kct_guition_gui_open(scene, KCT_GUI_DESKTOP);
}

/// @brief Dispatch first touch and captured drag events; release ends a gesture.
void kct_guition_gui_scene_touch(kct_guition_gui_scene *scene, bool pressed, uint16_t x, uint16_t y, uint64_t now)
{
    if(now < scene->now_microseconds)
    {
        return;
    }

    kct_guition_gui_scene_advance(scene, now);
    if(!pressed)
    {
        scene->touch_pressed = false;
        scene->drag_control = 0;
        return;
    }

    if(x >= KCT_GUI_WIDTH || y >= KCT_GUI_HEIGHT)
    {
        return;
    }

    if(scene->touch_pressed)
    {
        if(scene->drag_control == 1)
            kct_guition_gui_set_slider(scene, x);
        if(scene->drag_control == 2)
            kct_guition_gui_draw_canvas(scene, x, y, true);
    }
    else
    {
        scene->touches++;
        if(scene->dialog)
        {
            if(kct_guition_gui_inside(x, y, 116, 156, 232, 188))
            {
                scene->clicks = 0u;
                scene->dialog = false;
            }
            else if(kct_guition_gui_inside(x, y, 248, 156, 364, 188))
            {
                scene->dialog = false;
            }

            kct_guition_gui_mark_content(scene);
        }
        else if(y < 32 && x < 82)
        {
            kct_guition_gui_open(scene, KCT_GUI_DESKTOP);
        }
        else if(scene->page == KCT_GUI_DESKTOP)
        {
            for(unsigned int index = 0u; index < 6u; index++)
            {
                const int dx = (int)x - menu_x[index];
                const int dy = (int)y - menu_y[index];
                if(dx * dx + dy * dy <= 30 * 30)
                {
                    kct_guition_gui_open(scene, (kct_guition_gui_page)(index + 1u));
                    break;
                }
            }
        }
        else if(scene->page == KCT_GUI_CONTROLS)
        {
            if(scene->dropdown)
            {
                if(kct_guition_gui_inside(x, y, 252, 118, 468, 208))
                {
                    scene->choice = (unsigned int)(y - 118) / 30u;
                }
                scene->dropdown = false;
            }
            else if(kct_guition_gui_inside(x, y, 12, 42, 226, 78))
            {
                scene->clicks++;
            }
            else if(kct_guition_gui_inside(x, y, 12, 82, 115, 122))
            {
                scene->checked = !scene->checked;
            }
            else if(kct_guition_gui_inside(x, y, 120, 82, 238, 122))
            {
                scene->switched = !scene->switched;
            }
            else if(kct_guition_gui_inside(x, y, 252, 42, 468, 78))
            {
                scene->radio = x < 360 ? 0u : 1u;
            }
            else if(kct_guition_gui_inside(x, y, 12, 128, 238, 185))
            {
                scene->drag_control = 1;
                kct_guition_gui_set_slider(scene, x);
            }
            else if(kct_guition_gui_inside(x, y, 12, 196, 76, 238))
            {
                if(scene->spinner > 0u)
                    scene->spinner--;
            }
            else if(kct_guition_gui_inside(x, y, 162, 196, 226, 238))
            {
                if(scene->spinner < 99u)
                    scene->spinner++;
            }
            else if(kct_guition_gui_inside(x, y, 252, 82, 468, 118))
            {
                scene->dropdown = true;
            }
            else if(kct_guition_gui_inside(x, y, 252, 196, 468, 238))
            {
                scene->dialog = true;
            }
            kct_guition_gui_mark_content(scene);
        }
        else if(scene->page == KCT_GUI_LISTS)
        {
            if(y >= 38 && y < 74)
            {
                scene->tab = x < 240 ? 0u : 1u;
            }
            else if(scene->tab == 0u && y >= 80 && y < 230)
            {
                if(x >= 420)
                {
                    if(y < 120 && scene->list_offset > 0u)
                    {
                        scene->list_offset--;
                    }

                    if(y >= 190 && scene->list_offset < 7u)
                    {
                        scene->list_offset++;
                    }
                }
                else if(x >= 12)
                {
                    scene->selected_row = scene->list_offset + (unsigned int)(y - 80) / 30u;
                }
            }
            else if(scene->tab == 1u && y >= 112 && y < 232 && x >= 12 && x < 468)
            {
                scene->selected_row = (unsigned int)(y - 112) / 30u;
            }
            kct_guition_gui_mark_content(scene);
        }
        else if(scene->page == KCT_GUI_CHARTS)
        {
            if(y >= 204 && y < 246)
            {
                if(x < 240)
                {
                    scene->chart_paused = !scene->chart_paused;
                }
                else
                {
                    scene->chart_bars = !scene->chart_bars;
                }
                kct_guition_gui_mark_content(scene);
            }
        }
        else if(scene->page == KCT_GUI_TERMINAL)
        {
            kct_guition_gui_terminal_touch(scene, x, y);
        }
        else if(scene->page == KCT_GUI_CANVAS)
        {
            if(kct_guition_gui_inside(x, y, 12, 44, 452, 204))
            {
                scene->drag_control = 2;
                kct_guition_gui_draw_canvas(scene, x, y, false);
            }
            else if(y >= 212 && y < 248)
            {
                if(x < 300)
                    scene->palette = (unsigned int)x / 60u;
                else
                    memset(scene->canvas, 0, sizeof(scene->canvas));
                kct_guition_gui_mark_content(scene);
            }
        }
        else if(scene->page == KCT_GUI_SYSTEM)
        {
            if(kct_guition_gui_inside(x, y, 12, 196, 468, 238))
                scene->touches = 0u;
            kct_guition_gui_mark_content(scene);
        }
    }
    scene->touch_x = x;
    scene->touch_y = y;
    scene->touch_pressed = true;
    if(scene->page == KCT_GUI_SYSTEM)
    {
        kct_guition_gui_mark_content(scene);
    }
}

/// @brief Time-driven desktop pulse, chart samples and live diagnostics.
bool kct_guition_gui_scene_advance(kct_guition_gui_scene *scene, uint64_t now)
{
    if(now < scene->now_microseconds)
    {
        return false;
    }

    const uint64_t previous = scene->now_microseconds;
    const unsigned int animation = (unsigned int)((now / 16667u) % 64u);
    if(scene->page == KCT_GUI_DESKTOP && animation != scene->animation)
    {
        kct_guition_gui_mark(scene, (kct_guition_gui_rectangle){202, 102, 279, 178});
    }

    scene->animation = animation;
    if(!scene->chart_paused)
    {
        const uint64_t accumulated = scene->chart_accum_microseconds + now - previous;
        const unsigned int ticks = (unsigned int)((accumulated / 100000u) % 120u);
        scene->chart_accum_microseconds = accumulated % 100000u;
        scene->chart_tick = (scene->chart_tick + ticks) % 120u;
        if(scene->page == KCT_GUI_CHARTS && ticks != 0u)
        {
            kct_guition_gui_mark(scene, (kct_guition_gui_rectangle){0, 32, 480, 204});
        }
    }

    if(scene->page == KCT_GUI_SYSTEM &&
        (now - scene->start_microseconds) / 1000000u != (previous - scene->start_microseconds) / 1000000u)
    {
        kct_guition_gui_mark_content(scene);
    }
    scene->now_microseconds = now;
    kct_guition_gui_rectangle rectangle = {0};

    return kct_guition_gui_scene_next_dirty(scene, &rectangle);
}

/// @brief Render a labelled button with the shared black and gold theme.
static void kct_guition_gui_button(const kct_guition_gui_rectangle *clip, uint16_t *pixels,
    kct_guition_gui_rectangle rectangle, const char *label, bool active, int scale)
{
    kct_guition_gui_panel(clip, pixels, rectangle, active ? dark_gold : surface);
    int x = (rectangle.x_start + rectangle.x_end - (int)strlen(label) * 6 * scale) / 2;
    int y = (rectangle.y_start + rectangle.y_end - 7 * scale) / 2;
    kct_guition_gui_text(clip, pixels, x, y, label, scale, pale_gold);
}

static void kct_guition_gui_desktop(const kct_guition_gui_scene *scene, const kct_guition_gui_rectangle *clip,
    uint16_t *pixels)
{
    kct_guition_gui_circle(clip, pixels, 240, 140, 77, dark_gold);
    kct_guition_gui_circle(clip, pixels, 240, 140, 75, black);

    for(unsigned int index = 0u; index < 6u; index++)
    {
        const int x = menu_x[index];
        const int y = menu_y[index];
        kct_guition_gui_circle(clip, pixels, x, y, 30, gold);
        kct_guition_gui_circle(clip, pixels, x, y, 28, surface);
        const char *name = page_names[index + 1u];
        kct_guition_gui_text(clip, pixels, x - (int)strlen(name) * 3, y - 3, name, 1, pale_gold);
    }

    kct_guition_gui_circle(clip, pixels, 240, 140, 35, dark_gold);
    kct_guition_gui_circle(clip, pixels, 240, 140, 32, black);
    kct_guition_gui_circle(clip, pixels, 240, 140, 27, dark_gold);
    kct_guition_gui_circle(clip, pixels, 240, 140, 25, black);
    // A fixed-point lookup ring avoids trigonometry on the microcontroller.
    static const int ring_x[64] =
    {
        28, 28, 27, 27, 26, 25, 23, 22, 20, 18, 16, 13, 11, 8, 5, 3, 0, -3, -5, -8, -11, -13, -16,
        -18, -20, -22, -23, -25, -26, -27, -27, -28, -28, -28, -27, -27, -26, -25, -23, -22, -20,
        -18, -16, -13, -11, -8, -5, -3, 0, 3, 5, 8, 11, 13, 16, 18, 20, 22, 23, 25, 26, 27, 27, 28
    };

    static const int ring_y[64] =
    {
        0, 3, 5, 8, 11, 13, 16, 18, 20, 22, 23, 25, 26, 27, 27, 28, 28, 28, 27, 27, 26, 25, 23, 22,
        20, 18, 16, 13, 11, 8, 5, 3, 0, -3, -5, -8, -11, -13, -16, -18, -20, -22, -23, -25, -26,
        -27, -27, -28, -28, -28, -27, -27, -26, -25, -23, -22, -20, -18, -16, -13, -11, -8, -5, -3
    };

    kct_guition_gui_circle(clip, pixels, 240 + ring_x[scene->animation], 140 + ring_y[scene->animation], 3, gold);
    kct_guition_gui_text(clip, pixels, 222, 133, "KCT", 2, pale_gold);
    kct_guition_gui_text(clip, pixels, 16, 62, "TOUCH AN", 1, muted);
    kct_guition_gui_text(clip, pixels, 16, 76, "APP ICON", 1, muted);
    kct_guition_gui_text(clip, pixels, 371, 66, "ESP32-S3", 1, gold);
    kct_guition_gui_text(clip, pixels, 371, 80, "480 X 272", 1, muted);
}

static void kct_guition_gui_controls(const kct_guition_gui_scene *scene, const kct_guition_gui_rectangle *clip,
    uint16_t *pixels)
{
    char text[32];
    snprintf(text, sizeof(text), "BUTTON %u", scene->clicks);
    kct_guition_gui_button(clip, pixels, (kct_guition_gui_rectangle){12, 42, 226, 78}, text, false, 2);
    kct_guition_gui_panel(clip, pixels, (kct_guition_gui_rectangle){12, 88, 34, 110}, surface);

    if(scene->checked)
    {
        kct_guition_gui_line(clip, pixels, 17, 99, 22, 104, gold);
        kct_guition_gui_line(clip, pixels, 22, 104, 30, 93, gold);
    }

    kct_guition_gui_text(clip, pixels, 42, 95, "CHECK", 1, pale_gold);
    kct_guition_gui_panel(clip, pixels, (kct_guition_gui_rectangle){120, 88, 170, 110},
        scene->switched ? dark_gold : surface);
    kct_guition_gui_circle(clip, pixels, scene->switched ? 158 : 132, 99, 8, gold);
    kct_guition_gui_text(clip, pixels, 176, 95, "SWITCH", 1, pale_gold);

    for(unsigned int index = 0u; index < 2u; index++)
    {
        const int x = 264 + (int)index * 108;
        kct_guition_gui_circle(clip, pixels, x, 60, 10, gold);
        kct_guition_gui_circle(clip, pixels, x, 60, 8, black);
        if(scene->radio == index)
            kct_guition_gui_circle(clip, pixels, x, 60, 5, gold);
        kct_guition_gui_text(clip, pixels, x + 16, 56, index == 0u ? "RADIO A" : "RADIO B", 1, pale_gold);
    }

    snprintf(text, sizeof(text), "SLIDER %u%%", scene->slider);
    kct_guition_gui_text(clip, pixels, 12, 132, text, 2, pale_gold);
    kct_guition_gui_fill(clip, pixels, (kct_guition_gui_rectangle){34, 165, 211, 169}, dark_gold);
    const int knob = 34 + (int)(scene->slider * 176u / 100u);
    kct_guition_gui_fill(clip, pixels, (kct_guition_gui_rectangle){34, 165, knob + 1, 169}, gold);
    kct_guition_gui_circle(clip, pixels, knob, 167, 10, gold);
    kct_guition_gui_button(clip, pixels, (kct_guition_gui_rectangle){12, 196, 76, 238}, "-", false, 2);
    snprintf(text, sizeof(text), "%u", scene->spinner);
    kct_guition_gui_button(clip, pixels, (kct_guition_gui_rectangle){80, 196, 158, 238}, text, false, 2);
    kct_guition_gui_button(clip, pixels, (kct_guition_gui_rectangle){162, 196, 226, 238}, "+", false, 2);
    snprintf(text, sizeof(text), "%s V", choices[scene->choice]);
    kct_guition_gui_button(clip, pixels, (kct_guition_gui_rectangle){252, 82, 468, 118}, text, scene->dropdown, 2);
    kct_guition_gui_text(clip, pixels, 252, 140, "PROGRESS", 1, pale_gold);
    kct_guition_gui_panel(clip, pixels, (kct_guition_gui_rectangle){252, 154, 468, 177}, surface);
    kct_guition_gui_fill(clip, pixels,
        (kct_guition_gui_rectangle){255, 157, 255 + (int)(210u * scene->slider / 100u), 174}, gold);
    kct_guition_gui_button(clip, pixels, (kct_guition_gui_rectangle){252, 196, 468, 238}, "DIALOG", false, 2);
    if(scene->dropdown)
    {
        for(unsigned int i = 0u; i < 3u; i++)
        {
            kct_guition_gui_button(clip, pixels,
                (kct_guition_gui_rectangle){252, 118 + (int)i * 30, 468, 148 + (int)i * 30}, choices[i],
                i == scene->choice, 2);
        }
    }
    if(scene->dialog)
    {
        kct_guition_gui_panel(clip, pixels, (kct_guition_gui_rectangle){98, 88, 382, 200}, surface);
        kct_guition_gui_text(clip, pixels, 116, 104, "RESET BUTTON COUNT?", 2, pale_gold);
        kct_guition_gui_button(clip, pixels, (kct_guition_gui_rectangle){116, 156, 232, 188}, "OK", true, 2);
        kct_guition_gui_button(clip, pixels, (kct_guition_gui_rectangle){248, 156, 364, 188}, "CANCEL", false, 2);
    }
}

static void kct_guition_gui_lists(const kct_guition_gui_scene *scene, const kct_guition_gui_rectangle *clip,
    uint16_t *pixels)
{
    kct_guition_gui_button(clip, pixels, (kct_guition_gui_rectangle){12, 38, 238, 74}, "LIST", scene->tab == 0u, 2);
    kct_guition_gui_button(clip, pixels, (kct_guition_gui_rectangle){242, 38, 468, 74}, "TABLE", scene->tab == 1u, 2);

    if(scene->tab == 0u)
    {
        for(unsigned int i = 0u; i < 5u; i++)
        {
            unsigned int index = scene->list_offset + i;
            kct_guition_gui_button(clip, pixels,
                (kct_guition_gui_rectangle){12, 80 + (int)i * 30, 414, 109 + (int)i * 30}, list_names[index],
                scene->selected_row == index, 2);
        }

        kct_guition_gui_button(clip, pixels, (kct_guition_gui_rectangle){420, 80, 468, 120}, "UP", false, 1);
        kct_guition_gui_button(clip, pixels, (kct_guition_gui_rectangle){420, 190, 468, 230}, "DOWN", false, 1);
        kct_guition_gui_fill(clip, pixels, (kct_guition_gui_rectangle){440, 124, 448, 186}, surface);
        int thumb = 124 + (int)scene->list_offset * 6;
        kct_guition_gui_fill(clip, pixels, (kct_guition_gui_rectangle){440, thumb, 448, thumb + 20}, gold);
    }
    else
    {
        kct_guition_gui_text(clip, pixels, 24, 88, "COMPONENT       STATE", 2, pale_gold);
        const char *const rows[] =
            {"NV3041A        DISPLAY", "GT911          TOUCH", "ESP TIMER      CLOCK", "RGB565         PIXELS"};
        for(unsigned int i = 0u; i < 4u; i++)
        {
            kct_guition_gui_button(clip, pixels,
                (kct_guition_gui_rectangle){12, 112 + (int)i * 30, 468, 141 + (int)i * 30}, rows[i],
                scene->selected_row == i, 2);
        }
    }
}

static unsigned int kct_guition_gui_wave(unsigned int tick)
{
    const unsigned int value = (tick * 7u) % 40u;

    return value < 20u ? 10u + value * 4u : 10u + (40u - value) * 4u;
}

static void kct_guition_gui_charts(const kct_guition_gui_scene *scene, const kct_guition_gui_rectangle *clip,
    uint16_t *pixels)
{
    char text[30];
    const unsigned int value = kct_guition_gui_wave(scene->chart_tick);
    snprintf(text, sizeof(text), "LIVE DEMO %u%%", value);
    kct_guition_gui_text(clip, pixels, 12, 42, text, 2, pale_gold);
    kct_guition_gui_panel(clip, pixels, (kct_guition_gui_rectangle){12, 64, 292, 82}, surface);
    kct_guition_gui_fill(clip, pixels, (kct_guition_gui_rectangle){15, 67, 15 + (int)(274u * value / 100u), 79}, gold);
    kct_guition_gui_panel(clip, pixels, (kct_guition_gui_rectangle){12, 92, 292, 198}, surface);

    for(int y = 112; y < 198; y += 20)
    {
        kct_guition_gui_line(clip, pixels, 16, y, 288, y, dark_gold);
    }

    for(unsigned int i = 0u; i < 12u; i++)
    {
        const int x = 20 + (int)i * 23;
        const int y = 191 - (int)kct_guition_gui_wave((scene->chart_tick + i) % 120u);
        if(scene->chart_bars)
        {
            kct_guition_gui_fill(clip, pixels, (kct_guition_gui_rectangle){x, y, x + 14, 193}, gold);
        }
        else if(i > 0u)
        {
            const int previous_y = 191 - (int)kct_guition_gui_wave((scene->chart_tick + i - 1u) % 120u);
            kct_guition_gui_line(clip, pixels, x - 23, previous_y, x, y, gold);
        }
    }

    kct_guition_gui_circle(clip, pixels, 385, 123, 57, dark_gold);
    kct_guition_gui_circle(clip, pixels, 385, 123, 54, black);
    for(int i = 0; i < 11; i++)
    {
        const int x = 340 + i * 9;
        const int y = 76 + abs(i - 5) * 3;
        kct_guition_gui_circle(clip, pixels, x, y, 2, gold);
    }

    kct_guition_gui_line(clip, pixels, 385, 123, 345 + (int)(value * 80u / 100u), 88, gold);
    kct_guition_gui_circle(clip, pixels, 385, 123, 5, gold);
    snprintf(text, sizeof(text), "%u%%", value);
    kct_guition_gui_text(clip, pixels, 367, 148, text, 2, pale_gold);
    kct_guition_gui_button(clip, pixels, (kct_guition_gui_rectangle){12, 204, 236, 246},
        scene->chart_paused ? "RESUME" : "PAUSE", scene->chart_paused, 2);
    kct_guition_gui_button(clip, pixels, (kct_guition_gui_rectangle){244, 204, 468, 246},
        scene->chart_bars ? "LINE" : "BARS", false, 2);
}

static void kct_guition_gui_terminal(const kct_guition_gui_scene *scene, const kct_guition_gui_rectangle *clip,
    uint16_t *pixels)
{
    unsigned int end = scene->history_count - scene->history_scroll;
    unsigned int start = end > 5u ? end - 5u : 0u;

    for(unsigned int i = start; i < end; i++)
    {
        kct_guition_gui_text(clip, pixels, 8, 38 + (int)(i - start) * 13, scene->history[i], 1, pale_gold);
    }

    kct_guition_gui_button(clip, pixels, (kct_guition_gui_rectangle){442, 34, 478, 68}, "UP", false, 1);
    kct_guition_gui_button(clip, pixels, (kct_guition_gui_rectangle){442, 70, 478, 106}, "DN", false, 1);
    kct_guition_gui_panel(clip, pixels, (kct_guition_gui_rectangle){6, 106, 474, 124}, surface);
    kct_guition_gui_text(clip, pixels, 10, 111, ">", 1, gold);
    kct_guition_gui_text(clip, pixels, 22, 111, scene->command, 1, pale_gold);

    for(unsigned int row = 0u; row < 4u; row++)
    {
        for(size_t column = 0u; column < strlen(keyboard_rows[row]); column++)
        {
            const int x = keyboard_left[row] + (int)column * 46;
            const int y = 126 + (int)row * 24;
            const char label[] = {keyboard_rows[row][column], '\0'};
            kct_guition_gui_button(clip, pixels, (kct_guition_gui_rectangle){x, y, x + 44, y + 23}, label, false, 2);
        }
    }

    kct_guition_gui_button(clip, pixels, (kct_guition_gui_rectangle){2, 222, 78, 248}, "BACK", false, 1);
    kct_guition_gui_button(clip, pixels, (kct_guition_gui_rectangle){82, 222, 224, 248}, "SPACE", false, 1);
    kct_guition_gui_button(clip, pixels, (kct_guition_gui_rectangle){228, 222, 344, 248}, "ENTER", true, 1);
    kct_guition_gui_button(clip, pixels, (kct_guition_gui_rectangle){348, 222, 411, 248}, "HELP", false, 1);
    kct_guition_gui_button(clip, pixels, (kct_guition_gui_rectangle){415, 222, 478, 248}, "CLEAR", false, 1);
}

static void kct_guition_gui_canvas(const kct_guition_gui_scene *scene, const kct_guition_gui_rectangle *clip,
    uint16_t *pixels)
{
    kct_guition_gui_panel(clip, pixels, (kct_guition_gui_rectangle){10, 42, 454, 206}, black);
    for(int row = 0; row < KCT_GUI_CANVAS_ROWS; row++)
    {
        for(int column = 0; column < KCT_GUI_CANVAS_COLUMNS; column++)
        {
            const uint8_t colour = scene->canvas[row][column];
            if(colour != 0u)
            {
                kct_guition_gui_fill(clip, pixels,
                    (kct_guition_gui_rectangle){12 + column * 8, 44 + row * 8, 20 + column * 8, 52 + row * 8},
                    palette_colours[colour]);
            }
        }
    }

    for(unsigned int i = 0u; i < 5u; i++)
    {
        const int x = (int)i * 60 + 4;
        kct_guition_gui_panel(clip, pixels, (kct_guition_gui_rectangle){x, 212, x + 52, 246}, palette_colours[i]);
        if(scene->palette == i)
        {
            kct_guition_gui_circle(clip, pixels, x + 26, 229, 5, i == 0u ? gold : black);
        }
    }

    kct_guition_gui_button(clip, pixels, (kct_guition_gui_rectangle){302, 212, 468, 246}, "CLEAR", false, 2);
}

static void kct_guition_gui_system(const kct_guition_gui_scene *scene, const kct_guition_gui_rectangle *clip,
    uint16_t *pixels)
{
    char text[64];
    kct_guition_gui_text(clip, pixels, 12, 44, "GUITION JC4827W543C", 2, pale_gold);
    kct_guition_gui_text(clip, pixels, 12, 70, "ESP32-S3 / NV3041A / GT911", 2, gold);
    snprintf(text, sizeof(text), "UPTIME %llu S",
        (unsigned long long)((scene->now_microseconds - scene->start_microseconds) / 1000000u));
    kct_guition_gui_text(clip, pixels, 12, 100, text, 2, pale_gold);
    snprintf(text, sizeof(text), "TOUCH X %d Y %d", scene->touch_x, scene->touch_y);
    kct_guition_gui_text(clip, pixels, 12, 128, text, 2, pale_gold);
    snprintf(text, sizeof(text), "TOUCH COUNT %u", scene->touches);
    kct_guition_gui_text(clip, pixels, 12, 156, text, 2, pale_gold);
    kct_guition_gui_button(clip, pixels, (kct_guition_gui_rectangle){12, 196, 468, 238}, "RESET TOUCH COUNT", false, 2);
}

/// @brief Recompose a clipped RGB565 tile including the common desktop chrome.
bool kct_guition_gui_scene_render(const kct_guition_gui_scene *scene, const kct_guition_gui_rectangle *rectangle,
    uint16_t *pixels, size_t pixel_capacity)
{
    if(scene == NULL || rectangle == NULL || pixels == NULL || rectangle->x_start < 0 || rectangle->y_start < 0 ||
        rectangle->x_end > KCT_GUI_WIDTH || rectangle->y_end > KCT_GUI_HEIGHT ||
        rectangle->x_start >= rectangle->x_end || rectangle->y_start >= rectangle->y_end)
    {
        return false;
    }

    size_t width = (size_t)(rectangle->x_end - rectangle->x_start);
    size_t height = (size_t)(rectangle->y_end - rectangle->y_start);
    if(width * height > pixel_capacity)
    {
        return false;
    }

    kct_guition_gui_fill(rectangle, pixels, *rectangle, black);
    if(rectangle->y_start < 248 && rectangle->y_end > 32)
    {
        switch(scene->page)
        {
            case KCT_GUI_DESKTOP:
                kct_guition_gui_desktop(scene, rectangle, pixels);
                break;
            case KCT_GUI_CONTROLS:
                kct_guition_gui_controls(scene, rectangle, pixels);
                break;
            case KCT_GUI_LISTS:
                kct_guition_gui_lists(scene, rectangle, pixels);
                break;
            case KCT_GUI_CHARTS:
                kct_guition_gui_charts(scene, rectangle, pixels);
                break;
            case KCT_GUI_TERMINAL:
                kct_guition_gui_terminal(scene, rectangle, pixels);
                break;
            case KCT_GUI_CANVAS:
                kct_guition_gui_canvas(scene, rectangle, pixels);
                break;
            case KCT_GUI_SYSTEM:
                kct_guition_gui_system(scene, rectangle, pixels);
                break;
        }
    }

    if(rectangle->y_start < 32)
    {
        kct_guition_gui_fill(rectangle, pixels, (kct_guition_gui_rectangle){0, 0, 480, 32}, surface);
        kct_guition_gui_button(rectangle, pixels, (kct_guition_gui_rectangle){4, 3, 80, 29}, "HOME", false, 1);
        kct_guition_gui_text(rectangle, pixels, 94, 9, page_names[scene->page], 2, pale_gold);
        char text[24];
        snprintf(text, sizeof(text), "FPS:%u",
            (unsigned int)(scene->frames_per_second > 999u ? 999u : scene->frames_per_second));
        kct_guition_gui_text(rectangle, pixels, 374, 9, text, 2, gold);
        kct_guition_gui_line(rectangle, pixels, 0, 31, 479, 31, gold);
    }

    if(rectangle->y_end > 248)
    {
        kct_guition_gui_fill(rectangle, pixels, (kct_guition_gui_rectangle){0, 248, 480, 272}, surface);
        kct_guition_gui_line(rectangle, pixels, 0, 248, 479, 248, gold);
        kct_guition_gui_text(rectangle, pixels, 8, 256, "KCT DESKTOP / NATIVE TOUCH GUI", 1, muted);
        kct_guition_gui_text(rectangle, pixels, 382, 256, "JC4827W543C", 1, gold);
    }

    return true;
}

// End of file.
