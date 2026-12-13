/// @file kct_guition_football_sprite.c
/// @brief Original 33 x 33 football art as a shared LVGL image in flash.
/// License: GPL-3.0-or-later
#include "lvgl.h"
#include "kct_guition_football_scene.h"

// ARGB8888 pixels are stored in B, G, R, A order on the ESP32-S3.
#define T 0x00, 0x00, 0x00, 0x00
#define K 0x10, 0x10, 0x10, 0xff
#define W 0xff, 0xff, 0xff, 0xff
#define S 0xad, 0xae, 0xad, 0xff
_Alignas(4) static const uint8_t football_pixels[] = {
    T, T, T, T, T, T, T, T, T, T, T, T, T, T, T, K, K, K, T, T, T, T, T, T, T, T, T, T, T, T, T, T, T,
    T, T, T, T, T, T, T, T, T, T, T, K, K, K, K, K, K, K, K, K, K, K, T, T, T, T, T, T, T, T, T, T, T,
    T, T, T, T, T, T, T, T, T, K, W, K, K, K, K, K, K, K, K, K, K, K, W, K, T, T, T, T, T, T, T, T, T,
    T, T, T, T, T, T, T, K, W, W, W, K, K, K, K, K, K, K, K, K, K, K, W, W, W, K, T, T, T, T, T, T, T,
    T, T, T, T, T, T, K, W, W, W, W, W, W, K, K, K, K, K, K, K, W, W, W, W, W, W, K, T, T, T, T, T, T,
    T, T, T, T, T, W, W, W, W, W, W, W, W, W, K, K, K, K, K, W, W, W, W, W, W, W, W, W, T, T, T, T, T,
    T, T, T, T, K, W, W, W, W, W, W, W, W, W, W, W, K, W, W, W, W, W, W, W, W, W, W, W, K, T, T, T, T,
    T, T, T, K, K, K, W, W, W, W, W, W, W, W, W, W, S, W, W, W, W, W, W, W, W, W, W, K, K, K, T, T, T,
    T, T, T, K, K, K, W, W, W, W, W, W, W, W, W, W, S, W, W, W, W, W, W, W, W, W, W, K, K, K, T, T, T,
    T, T, K, K, K, K, W, W, W, W, W, W, W, W, W, W, S, W, W, W, W, W, W, W, W, W, W, K, K, K, K, T, T,
    T, T, K, K, K, K, W, W, W, W, W, W, W, W, W, W, K, W, W, W, W, W, W, W, W, W, W, K, K, K, K, T, T,
    T, K, K, K, K, K, K, W, W, W, W, W, W, W, W, K, K, K, W, W, W, W, W, W, W, W, K, K, K, K, K, K, T,
    T, K, K, K, K, K, K, W, W, W, W, W, W, K, K, K, K, K, K, K, W, W, W, W, W, W, K, K, K, K, K, K, T,
    T, K, K, K, K, K, K, S, S, W, W, W, K, K, K, K, K, K, K, K, K, W, W, W, S, S, K, K, K, K, K, K, T,
    T, K, K, K, K, K, W, W, W, S, K, K, K, K, K, K, K, K, K, K, K, K, K, S, W, W, W, K, K, K, K, K, T,
    K, K, K, K, K, W, W, W, W, W, K, K, K, K, K, K, K, K, K, K, K, K, K, W, W, W, W, W, K, K, K, K, K,
    K, K, K, K, W, W, W, W, W, W, W, K, K, K, K, K, K, K, K, K, K, K, W, W, W, W, W, W, W, K, K, K, K,
    K, W, K, W, W, W, W, W, W, W, W, K, K, K, K, K, K, K, K, K, K, K, W, W, W, W, W, W, W, S, K, S, K,
    T, W, W, W, W, W, W, W, W, W, W, K, K, K, K, K, K, K, K, K, K, K, W, W, W, W, W, W, W, S, S, S, T,
    T, W, W, W, W, W, W, W, W, W, W, K, K, K, K, K, K, K, K, K, K, K, W, W, W, W, W, W, W, S, S, S, T,
    T, K, W, W, W, W, W, W, W, W, W, W, K, K, K, K, K, K, K, K, K, W, W, W, W, W, W, W, W, S, S, K, T,
    T, K, W, W, W, W, W, W, W, W, W, W, K, K, K, K, K, K, K, K, K, W, W, W, W, W, W, W, S, S, S, K, T,
    T, T, W, W, W, W, W, W, W, W, W, S, W, W, W, W, W, W, W, W, W, S, W, W, W, W, W, W, S, S, S, T, T,
    T, T, K, W, W, W, W, W, W, W, W, S, W, W, W, W, W, W, W, W, W, S, W, W, W, W, W, S, S, S, K, T, T,
    T, T, T, W, K, K, K, K, K, K, K, W, W, W, W, W, W, W, W, W, W, W, K, K, K, K, K, K, K, S, T, T, T,
    T, T, T, K, K, K, K, K, K, K, K, W, W, W, W, W, W, W, W, W, W, W, K, K, K, K, K, K, K, K, T, T, T,
    T, T, T, T, K, K, K, K, K, K, K, K, W, W, W, W, W, W, W, W, W, K, K, K, K, K, K, K, K, T, T, T, T,
    T, T, T, T, T, K, K, K, K, K, K, K, W, W, W, W, W, W, W, W, W, K, K, K, K, K, K, K, T, T, T, T, T,
    T, T, T, T, T, T, K, K, K, K, K, K, K, W, W, W, W, W, W, W, K, K, K, K, K, K, K, T, T, T, T, T, T,
    T, T, T, T, T, T, T, K, K, K, K, K, K, S, S, S, S, S, S, S, K, K, K, K, K, K, T, T, T, T, T, T, T,
    T, T, T, T, T, T, T, T, T, K, K, K, S, S, S, S, S, S, S, S, S, K, K, K, T, T, T, T, T, T, T, T, T,
    T, T, T, T, T, T, T, T, T, T, T, K, K, S, S, S, S, S, S, S, K, K, T, T, T, T, T, T, T, T, T, T, T,
    T, T, T, T, T, T, T, T, T, T, T, T, T, T, T, K, K, K, T, T, T, T, T, T, T, T, T, T, T, T, T, T, T,
};
#undef T
#undef K
#undef W
#undef S

_Static_assert(sizeof(football_pixels) == KCT_FOOTBALL_DIAMETER * KCT_FOOTBALL_DIAMETER * 4,
    "Unexpected football image size");

const lv_image_dsc_t kct_guition_football_sprite = {
    .header = {
        .magic = LV_IMAGE_HEADER_MAGIC,
        .cf = LV_COLOR_FORMAT_ARGB8888,
        .w = KCT_FOOTBALL_DIAMETER,
        .h = KCT_FOOTBALL_DIAMETER,
        .stride = KCT_FOOTBALL_DIAMETER * 4
    },
    .data_size = sizeof(football_pixels),
    .data = football_pixels
};
