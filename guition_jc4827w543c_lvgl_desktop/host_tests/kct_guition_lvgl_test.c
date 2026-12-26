///
/// @file kct_guition_lvgl_test.c
///
/// @brief Native terminal and completed-refresh FPS regression checks.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kct_guition_lvgl_terminal.h"
#include "kct_lvgl_system_fps_meter.h"

static void kct_check(bool condition, const char *description)
{
    if(!condition) {
        fprintf(stderr, "FAIL: %s\n", description);
        exit(EXIT_FAILURE);
    }
}

static void kct_check_command(const char *command, const char *expected)
{
    char output[160];
    kct_check(kct_guition_terminal_execute(command, 123u, 42u, 19u, output,
        sizeof(output)) == KCT_TERMINAL_OUTPUT, "terminal output action");
    kct_check(strcmp(output, expected) == 0, command);
}

static void kct_test_terminal(void)
{
    kct_check_command("add 12 34", "Result: 46");
    kct_check_command("ADD -2147483648 -2147483648", "Result: -4294967296");
    kct_check_command("ADD 2147483647 2147483647", "Result: 4294967294");
    kct_check_command("ADD 2147483648 1", "Use two signed 32-bit integers");
    kct_check_command("ADD 1 2 extra", "Usage: ADD 12 34");
    kct_check_command("ADD foo", "Usage: ADD 12 34");
    kct_check_command("FPS", "Rendered FPS: 42");
    kct_check_command("UPTIME", "Uptime: 123 s");
    kct_check_command("STATUS", "FPS: 42  Touches: 19");
    kct_check_command("echo Hello world", "Hello world");
    kct_check_command("unknown", "Unknown command. Type HELP.");
    char output[5];
    kct_check(kct_guition_terminal_execute("CLEAR", 0, 0, 0, output, sizeof(output)) ==
        KCT_TERMINAL_CLEAR, "clear");
    kct_check(kct_guition_terminal_execute("HOME", 0, 0, 0, output, sizeof(output)) ==
        KCT_TERMINAL_HOME, "home");
    kct_guition_terminal_execute("ECHO abcdef", 0, 0, 0, output, sizeof(output));
    kct_check(strcmp(output, "abcd") == 0, "bounded output");
}

static void kct_test_fps(void)
{
    kct_lvgl_system_fps_meter meter = {0};
    kct_lvgl_system_fps_meter_begin(&meter, 0);
    // One rendered refresh per 25 ms, including multiple rendered-area notifications.
    for(int64_t tick = 0; tick < 1000000; tick += 25000) {
        kct_lvgl_system_fps_meter_begin(&meter, tick);
        kct_lvgl_system_fps_meter_refresh_started(&meter);
        kct_lvgl_system_fps_meter_render_started(&meter);
        kct_lvgl_system_fps_meter_render_started(&meter);
        kct_lvgl_system_fps_meter_refresh_finished(&meter);
        kct_lvgl_system_fps_meter_finish(&meter, tick + 1000);
    }
    kct_lvgl_system_fps_meter_begin(&meter, 1000000);
    kct_check(kct_lvgl_system_fps_meter_finish(&meter, 1000000) &&
        meter.frames_per_second == 40u, "40 completed refreshes, not 80 render areas");
    kct_lvgl_system_fps_meter_begin(&meter, 1500000);
    kct_lvgl_system_fps_meter_refresh_started(&meter);
    kct_lvgl_system_fps_meter_refresh_finished(&meter);
    kct_check(!kct_lvgl_system_fps_meter_finish(&meter, 1500000), "no early sample");
    kct_lvgl_system_fps_meter_begin(&meter, 2000000);
    kct_check(kct_lvgl_system_fps_meter_finish(&meter, 2000000) &&
        meter.frames_per_second == 0u, "empty refresh not counted");
    // A late sample uses actual elapsed time, not an assumed one-second window.
    kct_lvgl_system_fps_meter_begin(&meter, 2100000);
    for(unsigned int index = 0; index < 30; index++) {
        kct_lvgl_system_fps_meter_refresh_started(&meter);
        kct_lvgl_system_fps_meter_render_started(&meter);
        kct_lvgl_system_fps_meter_refresh_finished(&meter);
    }
    kct_check(kct_lvgl_system_fps_meter_finish(&meter, 3500000) &&
        meter.frames_per_second == 20u, "30 frames in 1.5 seconds");
}

int main(void)
{
    kct_test_terminal();
    kct_test_fps();
    puts("PASS: terminal commands, bounds, rendered refreshes, idle and delayed GPTimer samples.");
    return EXIT_SUCCESS;
}
// End of file.
