# KCT Framework by Kathenas — LVGL Witch Pumpkin Shy

A Halloween-themed LVGL aiming game in which a witch casts lightning at pumpkins.

## Purpose

Exercise LVGL scene graphics, touch gestures, timed charges, animated lightning and particle
effects, and I2S audio.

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
| Rendering | LVGL 9, RGB565 |
| Audio | NS4168 I2S amplifier |

## Features

- Witch with a pointed hat, wand and decorated fairground stall.
- Eight carved pumpkin targets and three casts per round.
- Charge indicator, forked lightning, sparks and pumpkin explosion effects.
- Per-cast results, blasts/score and FPS.
- Rising charge audio and a lightning burst, with optional mute.

## Requirements

- ESP-IDF 6.1.1 development environment.
- Compatible KCT Framework Core Components and Guition board profiles.
- Guition JC4827W543C and a USB connection for flashing.
- Core LVGL system and its managed LVGL dependency.

Keep both repositories in the same parent directory using their normal checkout names:

```text
kct_esp_idf_core_components/
kct_esp_idf_test_applications/
    guition_jc4827w543c_lvgl_witch_pumpkin_shy/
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

1. Drag the aiming control to choose the wand direction.
2. Hold **CAST** to charge the spell; release to fire.
3. On a successful hit, the pumpkin explodes and its destroyed state is retained for the rest of the
   round. Weak/missed/short casts do not earn a hit.
4. Complete the three casts and press **REPLAY** to start again.
5. Toggle **SOUND** / **MUTED** for audio; **NO SND** means audio is unavailable.

## Test procedure

### Hardware checklist

| Test | Expected result |
| --- | --- |
| Aim and charge | Wand tracks the aimed direction and the charge indicator rises. |
| Audio | The charge sound rises; firing produces a lightning burst. |
| Hit | Forked lightning and sparks strike the target; a successful hit explodes the pumpkin and increases the score. |
| Miss | No pumpkin is destroyed for an unsuccessful cast. |
| Round end | Three casts complete the round; restart restores targets. |
| Mute | Sound can be disabled without stopping the game. |

### Native tests

Run independently of the device and ESP-IDF using a native C compiler:

```sh
./build.zsh --host-test
./build.zsh --balanced-release --host-test
```

Native tests exercise aim, charge, outcomes, score and round state, explosion state and generated
sound samples; graphics and actual audible output require hardware verification.

Native tests do not establish firmware build success, real display behaviour or physical hardware
performance. Run the hardware checklist separately.

## Troubleshooting

- **Build fails:** confirm the ESP-IDF export environment, sibling repository layout and selected
  build profile.
- **Blank or incorrect display:** inspect the serial monitor and confirm the board profile, panel
  controller and power supply.
- **NO SND:** check audio initialisation and the NS4168/I2S profile.
- **Pumpkin remains intact:** a miss, short or weak cast is not a successful hit.

## Licence

GPL-3.0-or-later.

Developer: Philip Wyett, Kathenas.

This is a development and hardware test application, not production-grade firmware.

No assets, levels, branding or music from an existing commercial game are used.
