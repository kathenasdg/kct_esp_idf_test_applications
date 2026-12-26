#
# File: CMakeLists.txt
#
# Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
#
# License: GPL-3.0-or-later
#

idf_component_register(
    SRCS
        "kct_guition_football_test.c"
        "kct_guition_football_scene.c"
    PRIV_REQUIRES
        kct_device_session
        kct_touch_display_and_mcu_development_devices
        kct_device_configuration
        esp_driver_i2c
        kct_timers
        esp_timer
        freertos
        heap)

target_compile_options(${COMPONENT_LIB} PRIVATE -std=gnu17 -Wall -Wextra -Werror)
include("${CMAKE_CURRENT_LIST_DIR}/../../cmake/kct_application_build_configuration.cmake")
kct_apply_application_build_profile(${COMPONENT_LIB})
target_link_libraries(${COMPONENT_LIB} PRIVATE m)

# End of file.
