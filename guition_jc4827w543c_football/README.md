# KCT Framework by Kathenas — Football

A native RGB565 bouncing-football graphics and physics test.

## Purpose

Measure display load and exercise elapsed-time animation, fixed-point movement, collision handling
and touch controls without LVGL.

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
| Touch | GT911 capacitive touch |
| Rendering | Native KCT RGB565 |

## Features

- Green striped pitch and a 33 x 33 pixel football sprite.
- Up to 32 balls, with deterministic spawning and elastic collisions.
- Wall reflections, adaptive physics steps and frame-rate display.
- 32 x 16 pixel dirty-tile rendering; caller-owned scene state.

## Requirements

- ESP-IDF 6.1.1 development environment.
- Compatible KCT Framework Core Components and Guition board profiles.
- Guition JC4827W543C and a USB connection for flashing.

Keep both repositories in the same parent directory using their normal checkout names:

```text
kct_esp_idf_core_components/
kct_esp_idf_test_applications/
    guition_jc4827w543c_football/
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

The scene starts with one ball. Tap **+** to add a ball or **-** to remove the newest one. The
permitted range is zero to 32. A held touch should not repeatedly add or remove balls. Watch the
BALLS and FPS readouts while increasing and decreasing the load.

## Test procedure

### Hardware checklist

| Test | Expected result |
| --- | --- |
| Count limits | Zero and 32 balls are supported; counts stay in range. |
| Edge and pair collisions | Balls reflect from boundaries and collide with each other. |
| Touch | One press changes the count once. |
| Rendering | No persistent sprite trails or corrupted tiles. |
| Performance | Compare FPS at the same ball count with the LVGL Football test. |

### Native tests

Run independently of the device and ESP-IDF using a native C compiler:

```sh
./build.zsh --host-test
./build.zsh --balanced-release --host-test
```

Native tests cover fixed-point movement, boundaries, collision resolution, spawning, touch, FPS,
tile bounds and 32-ball stress.

Native tests do not establish firmware build success, real display behaviour or physical hardware
performance. Run the hardware checklist separately.

## Troubleshooting

- **Build fails:** confirm the ESP-IDF export environment, sibling repository layout and selected
  build profile.
- **Blank or incorrect display:** inspect the serial monitor and confirm the board profile, panel
  controller and power supply.
- **Low FPS:** compare the same build profile and ball count; inspect the serial log for transport
  errors.

## Licence

GPL-3.0-or-later.

Developer: Philip Wyett, Kathenas.

This is a development and hardware test application, not production-grade firmware.

No assets, levels, branding or music from an existing commercial game are used.
