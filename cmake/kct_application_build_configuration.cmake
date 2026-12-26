#
# File: kct_application_build_configuration.cmake
#
# Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
#
# License: GPL-3.0-or-later
#

# Match the core components' cache setting without requiring their profile module.
# Component-local options follow ESP-IDF's global compiler options.
set(KCT_BUILD_PROFILE "debug" CACHE STRING "KCT build profile: debug or balanced_release")
set_property(CACHE KCT_BUILD_PROFILE PROPERTY STRINGS debug balanced_release)

function(kct_apply_application_build_profile target)
    if(KCT_BUILD_PROFILE STREQUAL "debug")
        target_compile_options(${target} PRIVATE -Og -g)
    elseif(KCT_BUILD_PROFILE STREQUAL "balanced_release")
        target_compile_options(${target} PRIVATE -O3 -g)
    else()
        message(FATAL_ERROR "KCT_BUILD_PROFILE must be debug or balanced_release (got '${KCT_BUILD_PROFILE}')")
    endif()
endfunction()

# End of file.
