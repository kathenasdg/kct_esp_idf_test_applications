#
# File: CMakeLists.txt
#
# License: GPL-3.0-or-later
#

cmake_minimum_required(VERSION 3.16)

# Find the core components in the sibling repository.
get_filename_component(kct_root "${CMAKE_CURRENT_LIST_DIR}/../../kct_esp_idf_core_components" ABSOLUTE)
set(EXTRA_COMPONENT_DIRS
    "${kct_root}/kct_device_session"
    "${kct_root}/kct_storage_controllers"
    "${kct_root}/kct_timers"
    "${kct_root}/kct_device_configuration"
    "${kct_root}/kct_display_with_mcu_devices"
    "${kct_root}/kct_esp_microcontrollers"
    "${kct_root}/kct_io_expanders"
    "${kct_root}/kct_touch_controllers"
    "${kct_root}/kct_touch_display_and_mcu_development_devices"
    "${kct_root}/kct_lvgl_system")
foreach(kct_component IN LISTS EXTRA_COMPONENT_DIRS)
    if(NOT EXISTS "${kct_component}/CMakeLists.txt")
        message(FATAL_ERROR "Missing component: ${kct_component}. Keep kct_esp_idf_core_components next to kct_esp_idf_test_applications.")
    endif()
endforeach()
set(COMPONENTS main)

# The hardware test must not inherit a generic or unrelated board profile.
set(KCT_DISPLAY_WITH_MCU_CONFIGURATION_DEVICE "guition_jc4827w543c" CACHE STRING "Display profile" FORCE)
set(KCT_MCU_DEVELOPMENT_DEVICES_DEVICE "guition_jc4827w543c" CACHE STRING "MCU profile" FORCE)
set(KCT_DISPLAY_BACKENDS "qspi" CACHE STRING "Display backend" FORCE)
set(KCT_ENABLE_WIRELESS_CHECKS OFF CACHE BOOL "Wireless checks" FORCE)
set(KCT_ENABLE_EXECUTION_PROFILING OFF CACHE BOOL "Execution profiling" FORCE)
set(KCT_DISPLAY_NATIVE_ASYNC OFF CACHE BOOL "Native asynchronous transfers" FORCE)

set(KCT_LVGL_ASYNC_FLUSH OFF CACHE BOOL "Synchronous LVGL flushes" FORCE)
set(KCT_LVGL_INTERNAL_FIRST OFF CACHE BOOL "Prefer PSRAM for LVGL drawing" FORCE)

if(NOT DEFINED ENV{IDF_PATH} OR NOT EXISTS "$ENV{IDF_PATH}/tools/cmake/project.cmake")
    message(FATAL_ERROR "Source the ESP-IDF export.sh before configuring this test.")
endif()

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(kct_guition_lvgl_wireless_monitor)

if(NOT IDF_TARGET STREQUAL "esp32s3")
    message(FATAL_ERROR "The Guition JC4827W543C test requires ESP32-S3.")
endif()

# Reject stale generated SDK configurations that still enable Bluetooth.
if(CONFIG_BT_ENABLED)
    message(FATAL_ERROR "Bluetooth is not used by this monitor. Disable CONFIG_BT_ENABLED in menuconfig or select a fresh build directory.")
endif()

# End of file.
