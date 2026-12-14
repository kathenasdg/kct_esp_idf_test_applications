#
# File: CMakeLists.txt
#
# License: GPL-3.0-or-later
#

idf_component_register(
    SRCS
        "kct_guition_slalom_test.c"
        "kct_guition_slalom_scene.c"
        "kct_guition_slalom_sound.c"
    PRIV_REQUIRES
        kct_device_session
        kct_touch_display_controller
        kct_touch_controllers
        kct_device_configuration
        esp_driver_i2c
        kct_timers
        kct_audio_devices
        freertos
        heap)

target_compile_options(${COMPONENT_LIB} PRIVATE -std=gnu17 -Wall -Wextra -Werror)
target_link_libraries(${COMPONENT_LIB} PRIVATE m)

# End of file.
