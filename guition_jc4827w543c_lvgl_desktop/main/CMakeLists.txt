#
# File: CMakeLists.txt
#
# Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
#
# License: GPL-3.0-or-later
#

idf_component_register(
    SRCS
        "kct_guition_lvgl_desktop.c"
        "kct_guition_lvgl_terminal.c"
    PRIV_REQUIRES
        kct_device_session
        kct_timers
        kct_lvgl_system
        kct_touch_display_and_mcu_development_devices
        kct_device_configuration
        esp_driver_gpio
        esp_driver_gptimer
        esp_driver_i2c
        esp_timer
        freertos
        heap
        esp_hw_support)

target_compile_options(${COMPONENT_LIB} PRIVATE -std=gnu17 -Wall -Wextra -Werror)
include("${CMAKE_CURRENT_LIST_DIR}/../../cmake/kct_application_build_configuration.cmake")
kct_apply_application_build_profile(${COMPONENT_LIB})

target_compile_definitions(${COMPONENT_LIB} PRIVATE KCT_DESKTOP_GPTIMER_FPS=$<BOOL:${KCT_DESKTOP_GPTIMER_FPS}>
    KCT_DESKTOP_TOUCH_IRQ=$<BOOL:${KCT_DESKTOP_TOUCH_IRQ}>)

# End of file.
