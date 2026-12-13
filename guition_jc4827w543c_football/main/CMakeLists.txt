#
# File: CMakeLists.txt
#
# License: GPL-3.0-or-later
#

idf_component_register(
    SRCS
        "kct_guition_football_test.c"
        "kct_guition_football_scene.c"
    PRIV_REQUIRES
        kct_device_session
        kct_touch_display_controller
        kct_device_configuration
        esp_driver_i2c
        kct_timers
        esp_timer
        freertos
        heap)

target_compile_options(${COMPONENT_LIB} PRIVATE -std=gnu17 -Wall -Wextra -Werror)
target_link_libraries(${COMPONENT_LIB} PRIVATE m)

# End of file.
