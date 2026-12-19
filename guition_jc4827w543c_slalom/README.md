# KCT Framework by Kathenas — Slalom

A touchscreen downhill skiing game rendered with the native KCT graphics path.

## Purpose

Exercise continuous steering, fixed-step physics, level progression, multi-contact input, partial
rendering and I2S effects.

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
| Audio | NS4168 I2S amplifier |

## Features

- Four progressively larger courses (20, 40, 80 and 160 flags).
- Steering slider, directional flag markers, timer and error count.
- Falls, missed flags and finish-line detection.
- Fixed 5 ms simulation steps with dirty-scene snapshot rendering.
- Optional generated audio and mute control.

## Requirements

- ESP-IDF 6.1.1 development environment.
- Compatible KCT Framework Core Components and Guition board profiles.
- Guition JC4827W543C and a USB connection for flashing.

Keep both repositories in the same parent directory using their normal checkout names:

```text
kct_esp_idf_core_components/
kct_esp_idf_test_applications/
    guition_jc4827w543c_slalom/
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

1. Tap the start prompt. Follow the directional markers on the flags.
2. Drag the horizontal steering slider to the left or right; releasing returns it to centre for
   straight skiing.
3. Reach the finish before the time expires, with strictly fewer than 20 percent errors (missed
   flags plus falls).
4. Continue to the next level on success; retry after an unsuccessful course. Replay after finishing
   all four levels.
5. Use the sound control to mute/unmute when audio is available.

## Test procedure

### Hardware checklist

| Test | Expected result |
| --- | --- |
| Steering | Slider responds to drag and returns to the centre on release. |
| Flags and falls | Correct passes, missed flags and falls affect the counters as intended. |
| Time and errors | Timeout or reaching the 20 percent error threshold fails the course. |
| Progression | A successful finish unlocks the next course; four levels can be completed. |
| Audio/rendering | Effects, mute and animation remain responsive. |

### Native tests

Run independently of the device and ESP-IDF using a native C compiler:

```sh
./build.zsh --host-test
./build.zsh --balanced-release --host-test
```

Native tests cover steering, falls, timeouts, course generation, finish and error thresholds, dirty
snapshots, 5 ms physics and generated audio.

Native tests do not establish firmware build success, real display behaviour or physical hardware
performance. Run the hardware checklist separately.

## Troubleshooting

- **Build fails:** confirm the ESP-IDF export environment, sibling repository layout and selected
  build profile.
- **Blank or incorrect display:** inspect the serial monitor and confirm the
  board profile, panel controller and power supply.
- **Course fails unexpectedly:** check time remaining and the ERRORS/MAX counters; reaching 20
  percent errors fails the level.

## Licence

GPL-3.0-or-later.

Developer: Philip Wyett, Kathenas.

This is a development and hardware test application, not production-grade firmware.

No assets, levels, branding or music from an existing commercial game are used.
