#
# File: CMakeLists.txt
#
# Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
#
# License: GPL-3.0-or-later
#

idf_component_register(
    SRCS
        "kct_guition_colour_card.c"
        "kct_guition_colour_card_test.c"
    PRIV_REQUIRES
        kct_framework_version
        kct_device_configuration
        kct_display_with_mcu_devices
        kct_lvgl_system
        freertos
        log)

target_compile_options(${COMPONENT_LIB} PRIVATE -std=gnu17 -Wall -Wextra -Werror)
include("${CMAKE_CURRENT_LIST_DIR}/../../cmake/kct_application_build_configuration.cmake")
kct_apply_application_build_profile(${COMPONENT_LIB})
# Prefer compact code for this static diagnostic. Keep the default debug profile intact.
if(KCT_BUILD_PROFILE STREQUAL "balanced_release")
    target_compile_options(${COMPONENT_LIB} PRIVATE -Os)
endif()

# End of file.
