# KCT Framework by Kathenas — LVGL Desktop

An LVGL desktop-style demonstration of graphical widgets on the Guition display.

## Purpose

Exercise the KCT LVGL integration, touch input, widgets, navigation, canvas, timers and FPS
accounting.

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

## Features

- Desktop launcher with Controls, Lists, Charts, Terminal, Canvas and System pages.
- LVGL buttons, selection widgets, slider, spinbox and dialog.
- List and table, generated charts and on-screen keyboard.
- RGB565 drawing canvas and touch/system diagnostics.
- Local terminal commands and the KCT LVGL FPS meter.

## Requirements

- ESP-IDF 6.1.1 development environment.
- Compatible KCT Framework Core Components and Guition device profile.
- Guition JC4827W543C and a USB connection for flashing.
- Core LVGL system and its managed LVGL dependency.

Keep both repositories in the same parent directory using their normal checkout names:

```text
kct_esp_idf_core_components/
kct_esp_idf_test_applications/
    guition_jc4827w543c_lvgl_desktop/
```

## Building

Source the ESP-IDF environment (`export.sh`) and change to the application directory.

| Build profile | Optimisation | Build directory |
| --- | --- | --- |
| Debug (default) | `-Og -g` | `build/` |
| Balanced release | `-O2 -g` | `build-release/` |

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

| Page | Operation |
| --- | --- |
| Desktop | Select a demonstration page. |
| Controls | Exercise buttons, switches, selections, slider, spinbox and dialog. |
| Lists | Scroll the list and inspect the table. |
| Charts | Pause and resume updates and change chart type. |
| Terminal | Type a command with the keyboard and press RUN; try HELP or ADD 12 34. |
| Canvas | Choose GOLD, PALE, WHITE or ERASE, drag to draw, or press CLEAR. |
| System | Inspect uptime, touch statistics and FPS. |

The terminal supports local demonstration commands (HELP, CLEAR, UPTIME, FPS, STATUS, ABOUT, HOME,
ECHO and ADD), not an actual operating-system shell. Chart data is generated for the demonstration.

## Test procedure

### Hardware checklist

| Test | Expected result |
| --- | --- |
| Navigation | Open each page and return to the desktop. |
| Controls | Widgets respond and dialogs close normally. |
| Lists and charts | Scroll; pause/resume and change chart type. |
| Terminal | Commands return appropriate results; unknown commands are handled. |
| Canvas | Drawing, erase and clear respond to touch. |
| FPS | The counter changes with successful display refreshes. |

### Native tests

Run independently of the device and ESP-IDF using a native C compiler:

```sh
./build.zsh --host-test
./build.zsh --balanced-release --host-test
```

Native tests exercise the local terminal interpreter and the real KCT LVGL FPS meter. They require
the sibling core repository and do not instantiate LVGL widgets.

Native tests do not establish firmware build success, real display behaviour or physical hardware
performance. Run the hardware checklist separately.

## Troubleshooting

- **Build fails:** confirm the ESP-IDF export environment, sibling repository layout and selected
  build profile.
- **Blank or incorrect display:** inspect the serial monitor and confirm the board profile, panel
  controller and power supply.
- **Touch or widget issues:** check GT911 and display settings in the Guition profile and review the serial log.

## Licence

GPL-3.0-or-later.

Developer: Philip Wyett, Kathenas.

This is a development and hardware test application, not production-grade firmware.
