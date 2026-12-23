#
# File: CMakeLists.txt
#
# License: GPL-3.0-or-later
#

idf_component_register(
    SRCS
        "kct_guition_satellite_blaster_audio.c"
        "kct_guition_satellite_blaster_sound.c"
        "kct_guition_satellite_blaster_test.c"
        "kct_guition_satellite_blaster_game.c"
        "kct_guition_satellite_blaster_art.c"
    PRIV_REQUIRES
        kct_audio_devices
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
target_link_libraries(${COMPONENT_LIB} PRIVATE m)

# End of file.
