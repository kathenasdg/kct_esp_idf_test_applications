# KCT Framework by Kathenas — Coconut Shy

A touchscreen fairground game using the KCT native RGB565 renderer.

## Purpose

Exercise touch aiming, timed gestures, scene animation, collision detection and partial display
updates.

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

- Eight coconut targets, with three throws per round.
- Semicircular aim control and power indicator.
- Animated ball flight, knocked-down targets and per-shot results.
- Score, round summary and FPS display.
- Caller-owned scene state and 32 x 16 pixel dirty tiles.

## Requirements

- ESP-IDF 6.1.1 development environment.
- Compatible KCT Framework Core Components and Guition board profiles.
- Guition JC4827W543C and a USB connection for flashing.

Keep both repositories in the same parent directory using their normal checkout names:

```text
kct_esp_idf_core_components/
kct_esp_idf_test_applications/
    guition_jc4827w543c_coconut_shy/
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

1. Drag on the aiming semicircle to select the direction of the throw.
2. Hold **THROW** to increase power. Release to throw the ball.
3. Observe the result (HIT, WEAK, MISS or SHORT) and aim at another coconut.
4. After three throws, press **RESTART** to begin a new round.

## Test procedure

### Hardware checklist

| Test | Expected result |
| --- | --- |
| Aim and charge | Direction and power follow the touch gesture. |
| Successful throw | A standing coconut falls and the score advances. |
| Weak or missed throw | The attempt is used without a successful hit. |
| Round restart | Targets, results and score reset. |
| Rendering | Moving objects leave no trails; the FPS display updates. |

### Native tests

Run independently of the device and ESP-IDF using a native C compiler:

```sh
./build.zsh --host-test
./build.zsh --balanced-release --host-test
```

The native tests exercise aiming, charge, hit/miss outcomes, round completion, restart, FPS and
partial-render bounds.

Native tests do not establish firmware build success, real display behaviour or physical hardware
performance. Run the hardware checklist separately.

## Troubleshooting

- **Build fails:** confirm the ESP-IDF export environment, sibling repository
  layout and selected build profile.
- **Blank or incorrect display:** inspect the serial monitor and confirm the
  board profile, panel controller and power supply.
- **No hit:** check the aim and release power; a weak or short throw cannot knock down a target.

## Licence

GPL-3.0-or-later.

Developer: Philip Wyett, Kathenas.

This is a development and hardware test application, not production-grade firmware.
