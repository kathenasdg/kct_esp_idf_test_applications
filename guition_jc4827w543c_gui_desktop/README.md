# KCT Framework by Kathenas — GUI Desktop

A desktop-style touchscreen widget demonstration using the native KCT renderer.

## Purpose

Test navigation, touch hit testing, custom widgets, text, charts and drawing without LVGL.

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

- Desktop launcher and Controls, Lists, Charts, Terminal, Canvas and System pages.
- Buttons, checkboxes, switches, radios, slider, dropdown and a modal dialog.
- Scrollable demonstrations, generated charts and a drawing canvas.
- Local command interpreter and on-screen keyboard; no operating-system shell.
- Uptime, touch diagnostics and FPS with dirty-tile rendering.

## Requirements

- ESP-IDF 6.1.1 development environment.
- Compatible KCT Framework Core Components and Guition board profiles.
- Guition JC4827W543C and a USB connection for flashing.

Keep both repositories in the same parent directory using their normal checkout names:

```text
kct_esp_idf_core_components/
kct_esp_idf_test_applications/
    guition_jc4827w543c_gui_desktop/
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

| Page | Operation |
| --- | --- |
| Desktop | Open one of the six demonstration pages. |
| Controls | Change selections, adjust the slider and exercise the button counter and reset dialog. |
| Lists | Scroll the list and table. |
| Charts | Pause/resume generated data and switch between line and bar views. |
| Terminal | Use the on-screen keyboard; try HELP, STATUS, FPS, ECHO TEXT or ADD 12 34. |
| Canvas | Select a drawing colour, drag to draw, then CLEAR. |
| System | Inspect uptime, touch information and FPS. |

Return to the desktop to switch between demonstrations. Terminal commands are handled locally; they
do not execute commands on the host or ESP-IDF shell.

## Test procedure

### Hardware checklist

| Test | Expected result |
| --- | --- |
| Navigation | Every page opens and returns to the launcher. |
| Controls | Selections and values update, including modal handling. |
| Lists and charts | Scrolling, chart pause and chart type changes work. |
| Terminal | HELP and ADD 12 34 produce local responses. |
| Canvas | Touch draws in the selected colour; CLEAR resets the drawing. |
| System | Touch statistics and uptime update. |

### Native tests

Run independently of the device and ESP-IDF using a native C compiler:

```sh
./build.zsh --host-test
./build.zsh --balanced-release --host-test
```

The native tests exercise controls, list scrolling, chart behaviour, terminal commands, drawing,
system state and rendering bounds.

Native tests do not establish firmware build success, real display behaviour or physical hardware
performance. Run the hardware checklist separately.

## Troubleshooting

- **Build fails:** confirm the ESP-IDF export environment, sibling repository layout and selected
  build profile.
- **Blank or incorrect display:** inspect the serial monitor and confirm the board profile, panel
  controller and power supply.
- **Controls overlap or input is offset:** verify the board's display and touch configuration;
  compare against LVGL Desktop.

## Licence

GPL-3.0-or-later.

Developer: Philip Wyett, Kathenas.

This is a development and hardware test application, not production-grade firmware.
