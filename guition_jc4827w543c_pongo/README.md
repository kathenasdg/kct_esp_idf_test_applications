# KCT Framework by Kathenas — Pongo

A touchscreen paddle-and-ball game against a computer-controlled opponent.

## Purpose

Exercise continuous touch steering, fixed-step movement and collisions, scoring, native graphics and
I2S audio.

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

- Player paddle on the left and computer-controlled opponent on the right.
- Timed serves, ball reflections and paddle collisions.
- First to five points wins.
- Optional generated audio effects, mute control and FPS display.
- Partial dirty-tile drawing.

## Requirements

- ESP-IDF 6.1.1 development environment.
- Compatible KCT Framework Core Components and Guition board profiles.
- Guition JC4827W543C and a USB connection for flashing.

Keep both repositories in the same parent directory using their normal checkout names:

```text
kct_esp_idf_core_components/
kct_esp_idf_test_applications/
    guition_jc4827w543c_pongo/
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

Tap to start. Drag to move the player paddle vertically and return the ball. Watch the score and
serve prompts; the first side to reach five wins. Tap to begin another match when prompted. Use the
sound control to mute/unmute; NO AUDIO indicates unavailable audio.

## Test procedure

### Hardware checklist

| Test | Expected result |
| --- | --- |
| Paddle control | Paddle tracks vertical drags within its allowed area. |
| Collisions | Ball reflects from the top/bottom and paddle. |
| Serve and scoring | A missed return awards a point; the next serve begins. |
| Match completion | Five points ends the match; restart resets scores. |
| Audio | Effects are audible when enabled and available. |

### Native tests

Run independently of the device and ESP-IDF using a native C compiler:

```sh
./build.zsh --host-test
./build.zsh --balanced-release --host-test
```

Native tests cover timing, movement, collision, scoring, match restart, partial rendering and
generated audio/mute behaviour.

Native tests do not establish firmware build success, real display behaviour or physical hardware
performance. Run the hardware checklist separately.

## Troubleshooting

- **Build fails:** confirm the ESP-IDF export environment, sibling repository layout and selected
  build profile.
- **Blank or incorrect display:** inspect the serial monitor and confirm the board profile, panel
  controller and power supply.
- **NO AUDIO:** inspect the I2S audio initialisation and board profile.

## Licence

GPL-3.0-or-later.

Developer: Philip Wyett, Kathenas.

This is a development and hardware test application, not production-grade firmware.

No assets, levels, branding or music from an existing commercial game are used.
