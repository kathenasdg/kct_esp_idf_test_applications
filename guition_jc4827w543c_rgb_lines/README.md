# KCT Framework by Kathenas — RGB Lines

A static display transport diagnostic that draws repeating red, green and blue stripes.

## Purpose

Validate display initialisation, RGB565 channel ordering, row addressing and coverage using the KCT
device session without LVGL.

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
| Touch | GT911 (initialised; no touch interaction) |
| Rendering | Native KCT RGB565 |

## Features

- Repeating eight-pixel-high horizontal red, green and blue stripes.
- Explicit RGB565 values: red 0xf800, green 0x07e0 and blue 0x001f.
- Writes one display row at a time, covering all 480 x 272 pixels.
- Validates board and display configuration before drawing.
- Keeps the initialised session alive so the completed image remains visible.

## Requirements

- ESP-IDF 6.1.1 development environment.
- Compatible KCT Framework Core Components and Guition board profiles.
- Guition JC4827W543C and a USB connection for flashing.

Keep both repositories in the same parent directory using their normal checkout names:

```text
kct_esp_idf_core_components/
kct_esp_idf_test_applications/
    guition_jc4827w543c_rgb_lines/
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

This application's `sdkconfig.defaults` also selects 80 MHz QOUT flash and an error-level ESP-IDF
logging default as test settings. Informational ESP-IDF log messages may be suppressed even in the
debug build; ordinary `printf` output is unaffected. If more diagnostic logging is needed, adjust
the Log output configuration for the selected build profile. Existing profile-specific SDK
configurations may retain earlier values.

## Flashing and running

```sh
./build.zsh --port /dev/cu.usbmodemXXXX --monitor
```

Replace the example port with the actual device port. Confirm the correct board before flashing, as
this replaces the installed firmware. The script requests confirmation unless `--yes` is supplied.
Add `--balanced-release` to flash that profile instead of debug.

The application starts automatically after flashing and resetting the board.

## Operation

No input is needed. After startup, inspect the horizontal stripes and serial output. The success
message reports that all 480 x 272 pixels were written and asks the operator to verify the RGB
stripes visually. The combined display/touch session is initialised, but this application
does not read touch input. It does not animate or use LVGL.

## Test procedure

### Hardware checklist

| Test | Expected result |
| --- | --- |
| Colour ordering | Stripes repeat red, green, blue from the top. |
| Row addressing | Each stripe is eight pixels high, with no missing rows. |
| Coverage | All 480 x 272 pixels are written. |
| Stability | The final image remains visible. |
| Serial log | Successful transfer reports PASS; visual inspection is still required. |

### Native tests

This application has no native host-test target. Use the firmware build, serial output and physical
display checklist above.

## Troubleshooting

- **Build fails:** confirm the ESP-IDF export environment, sibling repository layout and selected
  build profile.
- **Blank or incorrect display:** inspect the serial monitor and confirm the board profile, panel
  controller and power supply.
- **Swapped colours or missing lines:** check the RGB565 transfer byte ordering, panel profile and
  QSPI connection.
- **Blank screen:** inspect configuration validation and transfer error messages.

## Licence

GPL-3.0-or-later.

Developer: Philip Wyett, Kathenas.

This is a development and hardware test application, not production-grade firmware.
