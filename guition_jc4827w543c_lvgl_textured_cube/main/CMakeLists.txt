#
# File: CMakeLists.txt
#
# License: GPL-3.0-or-later
#

idf_component_register(
    SRCS
        "kct_guition_lvgl_textured_cube.c"
        "kct_guition_cube.c"
        "kct_guition_cube_texture.c"
    PRIV_REQUIRES
        kct_touch_display_and_mcu_development_devices
        kct_timers
        kct_lvgl_system
        kct_device_configuration
        esp_driver_i2c
        heap)

target_compile_options(${COMPONENT_LIB} PRIVATE -std=gnu17 -Wall -Wextra -Werror)
include("${CMAKE_CURRENT_LIST_DIR}/../../cmake/kct_application_build_configuration.cmake")
kct_apply_application_build_profile(${COMPONENT_LIB})

# End of file.
