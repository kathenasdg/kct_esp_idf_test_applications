#
# File: CMakeLists.txt
#
# License: GPL-3.0-or-later
#

idf_component_register(
    SRCS
        "kct_display_with_mcu_devices_guition_jc4827w543c_rgb_lines_test.c"
    PRIV_REQUIRES
        kct_device_session
        kct_display_with_mcu_devices
        kct_device_configuration
        freertos)

target_compile_options(${COMPONENT_LIB} PRIVATE -std=gnu17 -Wall -Wextra -Werror)
include("${CMAKE_CURRENT_LIST_DIR}/../../cmake/kct_application_build_configuration.cmake")
kct_apply_application_build_profile(${COMPONENT_LIB})

# End of file.
