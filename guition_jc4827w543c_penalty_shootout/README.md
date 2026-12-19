# KCT Framework by Kathenas — Penalty Shootout

A two-player touchscreen penalty shootout rendered in native RGB565.

## Purpose

Exercise aiming, charge/release input, projectile flight, collision detection, alternating player
state and partial screen updates.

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

- Two players take five shots each against a moving goalkeeper.
- Direction control, shooting power and animated ball flight.
- GOAL, SAVED, WIDE and SHORT outcomes, player scores and match summary.
- Score and FPS display, with dirty-tile rendering.

## Requirements

- ESP-IDF 6.1.1 development environment.
- Compatible KCT Framework Core Components and Guition board profiles.
- Guition JC4827W543C and a USB connection for flashing.

Keep both repositories in the same parent directory using their normal checkout names:

```text
kct_esp_idf_core_components/
kct_esp_idf_test_applications/
    guition_jc4827w543c_penalty_shootout/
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

1. Aim using the semicircular control.
2. Hold **SHOOT** to charge the kick, then release to shoot.
3. Observe the result and pass the device to the next player.
4. After both players take five shots, inspect the winner or draw and choose **RESTART** for a new
   match.

## Test procedure

### Hardware checklist

| Test | Expected result |
| --- | --- |
| Aim and charge | Direction and shooting power respond. |
| Goal and save | A valid goal increases the current player's score; a save does not. |
| Miss | Wide and short kicks consume a shot without scoring. |
| Match | Players alternate, five attempts each; restart clears scores. |

### Native tests

Run independently of the device and ESP-IDF using a native C compiler:

```sh
./build.zsh --host-test
./build.zsh --balanced-release --host-test
```

Native tests cover aim, charge, flight, goalkeeper and goal outcomes, turn progression, restart, FPS
and rendering bounds.

Native tests do not establish firmware build success, real display behaviour or physical hardware
performance. Run the hardware checklist separately.

## Troubleshooting

- **Build fails:** confirm the ESP-IDF export environment, sibling repository layout and selected
  build profile.
- **Blank or incorrect display:** inspect the serial monitor and confirm the board profile, panel
  controller and power supply.
- **Unexpected shot result:** check the aim, release power and goalkeeper position.

## Licence

GPL-3.0-or-later.

Developer: Philip Wyett, Kathenas.

This is a development and hardware test application, not production-grade firmware.

No assets, levels, branding or music from an existing commercial game are used.
