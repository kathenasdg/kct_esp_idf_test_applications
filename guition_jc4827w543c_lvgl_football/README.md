# KCT Framework by Kathenas — LVGL Football

An independent LVGL version of the native bouncing-football test.

## Purpose

Compare LVGL rendering and physics with the original native Football application under a variable
sprite load.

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

- Zero to 32 moving footballs; one ball at startup.
- Native-size transparent ARGB8888 football sprite, green pitch and touch buttons.
- Fixed-point movement, wall reflections, elastic pair collisions and adaptive steps.
- LVGL FPS meter counts successful completed refreshes.

## Requirements

- ESP-IDF 6.1.1 development environment.
- Compatible KCT Framework Core Components and Guition board profiles.
- Guition JC4827W543C and a USB connection for flashing.
- Core components providing the LVGL system (managed LVGL ^9.6.0), device session, timers and
  Guition board profiles. The ESP-IDF Component Manager fetches managed dependencies on the first
  build.

The optional SD card is not mounted.

Keep both repositories in the same parent directory using their normal checkout names:

```text
kct_esp_idf_core_components/
kct_esp_idf_test_applications/
    guition_jc4827w543c_lvgl_football/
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

The 480 x 272 display starts with one football. The green stripes, original 33 x 33 pixel football,
and positions of the FPS, BALLS, minus and plus panels are retained. Tap + to add a ball or - to
remove the newest one. The range is 0 to 32. The buttons disable at the limits; holding or dragging
a finger does not repeat the action. Balls bounce against the screen edges and each other, and pass
behind the controls. The FPS counter measures completed LVGL refreshes rather than the animation
timer frequency.

- `kct_guition_lvgl_football.c` owns the device session and LVGL system. It creates LVGL image
  objects, pitch stripes, labels and buttons. Only the LVGL owner task changes widgets or reads
  touch.
- `kct_guition_football_scene.c` retains the original deterministic spawning, fixed-point movement,
  wall reflections, elastic collision solver and adaptive physics steps. The old software renderer,
  tile tracking, custom glyphs, hit testing and FPS accounting are removed.
- `kct_guition_football_sprite.c` contains the original football converted to a transparent ARGB8888
  LVGL image. All ball objects share the same 4,356-byte read-only image in flash; no per-ball pixel
  buffer is allocated.
- The animation uses a 16 ms LVGL timer and actual elapsed microseconds. The original 100 ms cap
  prevents a large catch-up after a stall. `kct_timers` uses an ESP Timer alarm to sleep until
  LVGL's next processing deadline. No extra application worker task or dedicated GPTimer is needed.
- Touch uses the device session, with a non-destructive GT911 data-ready read to distinguish an
  absent report from a finger release. A failed read retains the last contact state and logs changes
  in communication status. Only a new contact can activate a button.
- `kct_lvgl_system_fps_meter` counts refreshes after successful drawing and flush completion. Idle
  refreshes do not count; a changed FPS label may itself cause one refresh.

The application no longer allocates its own 15,360-byte RGB565 tile buffer. LVGL owns the partial
RGB565 drawing buffer, which prefers PSRAM through `KCT_LVGL_INTERNAL_FIRST=OFF`. The default core
resource setting is 16 KiB, rounded down to whole rows; the startup log reports the actual size and
location. Larger ordinary allocations prefer PSRAM, with 32 KiB of internal memory reserved for DMA
and other internal-only uses. Small physics and UI state remains in normal memory. The existing QSPI
DMA buffers remain internal. This is not a claim of reduced total RAM compared with the original
renderer: LVGL adds widget, style and rendering overhead.

Synchronous flushes are used. The device session outlives LVGL, and the animation timer is removed
before LVGL cleanup. The firmware stops and reports graphics or timer errors. Touch communication
errors are logged and retried on the next LVGL input read.

## Test procedure

### Hardware checklist

| Test | Expected result |
| --- | --- |
| Sprite transparency | Transparent corners and no trails. |
| Count limits | Remove all balls; add up to 32; buttons disable at limits. |
| Held touch | Only one ball is added or removed. |
| Collision | Balls bounce from the display boundaries and each other. |
| Performance | Compare FPS and startup RAM/PSRAM statistics at matching ball counts with native Football. |

### Native tests

Run independently of the device and ESP-IDF using a native C compiler:

```sh
./build.zsh --host-test
./build.zsh --balanced-release --host-test
```

The native physics tests include boundary, collision, spawning and 20,000-step 32-ball stress tests,
plus count-limit and idle-state checks. LVGL rendering and touch require hardware verification.

Native tests do not establish firmware build success, real display behaviour or physical hardware
performance. Run the hardware checklist separately.

## Troubleshooting

- **Build fails:** confirm the ESP-IDF export environment, sibling repository layout and selected
  build profile.
- **Blank or incorrect display:** inspect the serial monitor and confirm the board profile, panel
  controller and power supply.
- **Memory pressure or low FPS:** inspect the actual draw buffer size/location and available
  internal RAM/PSRAM; the LVGL implementation adds widget and rendering overhead.

## Licence

GPL-3.0-or-later.

Developer: Philip Wyett, Kathenas.

This is a development and hardware test application, not production-grade firmware.
