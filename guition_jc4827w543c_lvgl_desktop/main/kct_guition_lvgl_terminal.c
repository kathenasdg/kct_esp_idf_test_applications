///
/// @file kct_guition_lvgl_terminal.c
///
/// @brief Safe, bounded desktop commands without arbitrary shell execution.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <ctype.h>
#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kct_guition_lvgl_terminal.h"

kct_guition_terminal_action kct_guition_terminal_execute(const char *command, uint64_t uptime_seconds, uint32_t fps,
    uint32_t touches, char *output, size_t capacity)
{
    if(output == NULL || capacity == 0u)
        return KCT_TERMINAL_OUTPUT;
    output[0] = '\0';
    if(command == NULL)
        return KCT_TERMINAL_OUTPUT;
    while(isspace((unsigned char)*command))
        command++;
    char name[16] = {0};
    size_t length = 0u;
    while(command[length] != '\0' && !isspace((unsigned char)command[length]) && length < sizeof(name) - 1u)
    {
        name[length] = (char)toupper((unsigned char)command[length]);
        length++;
    }
    const char *argument = command + length;
    while(isspace((unsigned char)*argument))
        argument++;
    if(strcmp(name, "CLEAR") == 0 && !*argument)
        return KCT_TERMINAL_CLEAR;
    if(strcmp(name, "HOME") == 0 && !*argument)
        return KCT_TERMINAL_HOME;
    if(strcmp(name, "HELP") == 0)
    {
        snprintf(output, capacity, "HELP CLEAR HOME ABOUT\nUPTIME FPS STATUS ECHO ADD");
    }
    else if(strcmp(name, "ABOUT") == 0)
    {
        snprintf(output, capacity, "Guition JC4827W543C / ESP32-S3 / LVGL 9");
    }
    else if(strcmp(name, "UPTIME") == 0)
    {
        snprintf(output, capacity, "Uptime: %" PRIu64 " s", uptime_seconds);
    }
    else if(strcmp(name, "FPS") == 0)
    {
        snprintf(output, capacity, "Rendered FPS: %" PRIu32, fps);
    }
    else if(strcmp(name, "STATUS") == 0)
    {
        snprintf(output, capacity, "FPS: %" PRIu32 "  Touches: %" PRIu32, fps, touches);
    }
    else if(strcmp(name, "ECHO") == 0)
    {
        snprintf(output, capacity, "%s", argument);
    }
    else if(strcmp(name, "ADD") == 0)
    {
        char *end = NULL;
        errno = 0;
        const long long first = strtoll(argument, &end, 10);
        if(end == argument || errno == ERANGE || !isspace((unsigned char)*end))
        {
            snprintf(output, capacity, "Usage: ADD 12 34");
            return KCT_TERMINAL_OUTPUT;
        }
        argument = end;
        errno = 0;
        const long long second = strtoll(argument, &end, 10);
        if(end == argument || errno == ERANGE || first < INT32_MIN || first > INT32_MAX || second < INT32_MIN ||
            second > INT32_MAX)
        {
            snprintf(output, capacity, "Use two signed 32-bit integers");
            return KCT_TERMINAL_OUTPUT;
        }
        while(isspace((unsigned char)*end))
            end++;
        if(*end)
            snprintf(output, capacity, "Usage: ADD 12 34");
        else
            snprintf(output, capacity, "Result: %lld", first + second);
    }
    else if(*name)
    {
        snprintf(output, capacity, "Unknown command. Type HELP.");
    }
    return KCT_TERMINAL_OUTPUT;
}

// End of file.
