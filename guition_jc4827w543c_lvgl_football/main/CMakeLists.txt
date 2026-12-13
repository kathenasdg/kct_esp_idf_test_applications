# License: GPL-3.0-or-later
idf_component_register(
    SRCS "kct_guition_lvgl_football.c" "kct_guition_football_scene.c"
        "kct_guition_football_sprite.c"
    PRIV_REQUIRES kct_device_session kct_timers kct_lvgl_system
        kct_device_configuration esp_driver_i2c esp_timer heap esp_hw_support)
target_compile_options(${COMPONENT_LIB} PRIVATE -std=gnu17 -Wall -Wextra -Werror)
target_link_libraries(${COMPONENT_LIB} PRIVATE m)
