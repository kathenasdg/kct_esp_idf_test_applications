# License: GPL-3.0-or-later
idf_component_register(SRCS "kct_guition_witch_test.c" "kct_guition_witch_scene.c"
    "kct_guition_witch_art.c" "kct_guition_witch_sound.c" "kct_guition_witch_audio.c"
    PRIV_REQUIRES kct_device_session kct_lvgl_system kct_audio_devices kct_device_configuration
        esp_driver_i2c kct_timers esp_timer freertos heap)
target_compile_options(${COMPONENT_LIB} PRIVATE -std=gnu17 -Wall -Wextra -Werror)
