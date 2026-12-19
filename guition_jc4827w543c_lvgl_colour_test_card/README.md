# KCT Framework by Kathenas — LVGL Colour Test Card

A static, pixel-accurate LVGL display diagnostic for the Guition JC4827W543C.

## Purpose

Verify display colour ordering, intensity levels, pixel addressing and geometry. The current KCT
Framework version appears in the top-right corner.

## Target hardware

| Item | Specification |
| --- | --- |
| Board | Guition JC4827W543C |
| Microcontroller module | ESP32-S3-WROOM-1-N4R8 |
| Flash | 4 MB |
| External PSRAM | 8 MB |
| Display controller | NV3041A |
| Display interface | QSPI |
| Resolution | 480 x 272 pixels |
| Colour format | RGB565 |
| Touch | Not initialised |
| Rendering | LVGL 9, RGB565 |

## Features

- Eight full-amplitude colour bars, in order: white, yellow, cyan, green, magenta, red, blue and
  black. These use explicit native RGB565 values.
- Sixteen evenly spaced eight-bit grey input levels (0 to 255, step 17), quantised to RGB565.
- Red, green, blue and grey intensity ramps. The red and blue ramps include all 32 possible channel
  codes, the green ramp all 64. These are intentional RGB565 quantisation steps, not a calibrated
  continuous luminance ramp.
- One-pixel checkerboard, one-pixel vertical and horizontal stripe panels: test pixel mapping,
  scaling, dropped lines and interpolation.
- Concentric circle outlines and a crosshair: check geometry and aspect ratio.
- Five near-black inputs (0, 8, 16, 24, 32) and five near-white inputs (223, 231, 239, 247, 255),
  each quantised to RGB565: check shadow and highlight separation.
- One-pixel outer frame and edge-midpoint ticks: check that the complete configured display area is
  visible.

## Requirements

- ESP-IDF 6.1.1 development environment.
- Compatible KCT Framework Core Components and Guition board profiles.
- Guition JC4827W543C and a USB connection for flashing.
- Core components with the macro-free `kct_framework_version` component
  (`kct_framework_version_format_name(char *, size_t)`). Apply the matching core version patch first if
  needed.
- Core LVGL system and its managed LVGL dependency.

Keep both repositories in the same parent directory using their normal checkout names:

```text
kct_esp_idf_core_components/
kct_esp_idf_test_applications/
    guition_jc4827w543c_lvgl_colour_test_card/
```

## Building

Source the ESP-IDF environment (`export.sh`) and change to the application directory.

| Build profile | Optimisation | Build directory |
| --- | --- | --- |
| Debug (default) | `-Og -g` | `.build/` |
| Balanced release | `-O2 -g` | `.build-release/` |

```sh
./build.zsh --build-only
./build.zsh --balanced-release --build-only
```

Each profile uses a separate SDK configuration. Use `--debug` to select debug explicitly. The
repository's `build_all.zsh` discovers this application automatically.

## Flashing and running

```sh
./build.zsh --port /dev/cu.usbmodemXXXX --monitor
```

Replace the example port with the actual device port. Confirm the correct board before flashing, as
this replaces the installed firmware. The script requests confirmation unless `--yes` is supplied.
Add `--balanced-release` to flash that profile instead of debug.

The test card appears automatically and remains static.

## Operation

The card appears automatically; no user input is required. Touch, SD-card storage, audio and
wireless radios are not initialised. No external graphics assets are needed.

The header displays the full KCT Framework name and version in the top-right corner using
`kct_framework_version_format_name()`. The application does not hard-code the release date or revision.
Rebuilding after an update to the core version constant updates this displayed value automatically.

The card is generated once in a 261,120-byte native RGB565 image buffer (480 x 272 x 2 bytes)
allocated in PSRAM and drawn by LVGL at its original size, without scaling, alpha blending or colour
correction. LVGL labels are confined to reserved margins around the patterns. The KCT framework
owns and manages the display transport and the LVGL draw buffer separately. After the first frame,
only ordinary LVGL timers are processed; the test card does not animate or repeatedly regenerate its
pixels. One complete repaint is attempted after a reported synchronous display transfer error.

This is a visual hardware diagnostic, not a colorimetric measurement, official broadcast reference
pattern, gamma calibration or guarantee of panel accuracy.

## Test procedure

### Hardware checklist

| Test | Expected result |
| --- | --- |
| Colour bars | White, yellow, cyan, green, magenta, red, blue and black in order. |
| Intensity ramps | Increasing intensity with correct RGB565 channel order. |
| Checkerboard and stripes | Individual pixels and lines remain visible. |
| Geometry | Circles remain circular and the crosshair is aligned. |
| Screen boundary | The one-pixel outer border and midpoint ticks are visible. |
| Shadow and highlight detail | Adjacent near-black and near-white patches are distinguishable. |
| Framework version | Matches the version in the compiled core components. |
| Stability | The completed card remains static. |

### Native tests

Run independently of the device and ESP-IDF using a native C compiler:

```sh
./build.zsh --host-test
./build.zsh --balanced-release --host-test
```

Native tests exercise pixel values, channel code coverage, frame geometry, small buffer rejection,
memory boundaries and integration with the real framework version formatter. They do not exercise
actual LVGL rendering, panel transmission or hardware colour reproduction.

Set `KCT_CORE_TEST_ROOT` if the core repository used by the native tests is at a different location.

Native tests do not establish firmware build success, real display behaviour or physical hardware
performance. Run the hardware checklist separately.

## Troubleshooting

- **Build fails:** confirm the ESP-IDF export environment, sibling repository layout and selected
  build profile.
- **Blank or incorrect display:** inspect the serial monitor and confirm the board profile, panel
  controller and power supply.
- **Missing version component:** install the macro-free core version component and verify the
  repository layout.
- **Incorrect colour:** check the panel colour format and channel/byte order.

## Licence

GPL-3.0-or-later.

Developer: Philip Wyett, Kathenas.

This is a development and hardware test application, not production-grade firmware.
