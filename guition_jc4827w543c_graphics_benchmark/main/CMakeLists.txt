#
# File: CMakeLists.txt
#
# License: GPL-3.0-or-later
#

idf_component_register(
    SRCS
        "kct_guition_graphics_benchmark_test.c"
        "kct_guition_graphics_benchmark.c"
    PRIV_REQUIRES
        kct_display_with_mcu_devices
        freertos
        kct_device_session
        kct_device_configuration
        kct_touch_controllers
        kct_lvgl_system
        kct_timers
        heap)

target_compile_options(${COMPONENT_LIB} PRIVATE -std=gnu17 -Wall -Wextra -Werror)
include("${CMAKE_CURRENT_LIST_DIR}/../../cmake/kct_application_build_configuration.cmake")
kct_apply_application_build_profile(${COMPONENT_LIB})
if(KCT_BUILD_PROFILE STREQUAL "balanced_release")
    # Restrict aggressive loop optimisation to the pixel generator.
    set_property(SOURCE "kct_guition_graphics_benchmark.c" APPEND PROPERTY COMPILE_OPTIONS -O3)
endif()

# End of file.
