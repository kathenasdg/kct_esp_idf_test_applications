# KCT Framework by Kathenas — LVGL Prism Drop

An original falling-block puzzle game combining three-, four- and five-cell crystal pieces with a
neon-inspired LVGL interface.

## Purpose

Exercise LVGL rendering, touch controls, animation, partial display updates, timers and
deterministic game logic using the KCT Framework Core Components.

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
| Rendering | LVGL 9 |

## Features

- Original 12-column, 15-row playfield and eight mixed-polyomino shapes.
- Faceted, shaded RGB565 jewels, recessed grid and coloured landing outline.
- Two upcoming pieces, score, session best, cleared rows, level and row chain.
- Animated light sweep across completed rows before they collapse.
- Two independent rotation directions, lateral movement, soft and hard drop.
- Six equally spaced arrow buttons from left to right across the screen bottom.
- Shuffle-bag piece generation, wall kicks, lock delay and increasing speed.
- Play, pause, resume and replay on game over.
- No network, SD-card storage, audio or downloaded artwork.

The artwork is generated in C rather than loaded from image files. LVGL owns the surrounding
gradient panels, labels, progress bar, arrow controls and canvases. Both RGB565 canvas buffers
(61,440 and 16,384 bytes, respectively) are allocated in PSRAM, separate from the framework's
display draw buffer. The model has no dynamic allocation. All LVGL and game access is confined to
one application task; the game advances independently of the drawing rate.

## Requirements

- ESP-IDF 6.1.1 development environment.
- Compatible KCT Framework Core Components, including the LVGL system (managed LVGL ^9.6.0), device
  session, timers and GT911 fresh-report API.
- A Guition JC4827W543C and USB connection for flashing.

Keep the repositories in the same parent directory:

```text
kct_esp_idf_core_components/
kct_esp_idf_test_applications/
    cmake/
    scripts/
    guition_jc4827w543c_lvgl_prism_drop/
```

If using the standalone application ZIP, extract its application directory into the existing test
applications repository. The shared CMake and build profile scripts are supplied by that repository.
The Git patch also updates the repository's application index.

## Building

Source the ESP-IDF environment (`export.sh`) and change to the application
directory.

| Build profile | Optimisation | Build directory |
| --- | --- | --- |
| Debug (default) | `-Og -g` | `.build/` |
| Balanced release | `-O2 -g` | `.build-release/` |

```sh
./build.zsh --build-only
./build.zsh --balanced-release --build-only
```

Each profile uses a separate SDK configuration. The repository's `build_all.zsh` discovers the
application automatically. The supplied defaults retain the archive's experimental 80 MHz QOUT flash
and error-level ESP-IDF logging settings. If diagnostic logs are needed, adjust the selected build
profile's Log output configuration.

## Flashing and running

```sh
./build.zsh --port /dev/cu.usbmodemXXXX --monitor
```

Replace the port with the device's actual serial port. Flashing replaces the installed firmware. The
script asks for confirmation unless `--yes` is supplied. Add `--balanced-release` to flash that
profile instead of debug.

## Operation

Press **PLAY** in the top-right corner. The goal is to fill complete horizontal rows using the
falling crystal shapes. A completed row is removed, and the remaining rows descend. If an incoming
piece cannot fit, the run ends. Press **REPLAY** to start a new run; the best score is kept for the
current powered session only.

| Bottom button (left to right) | Action |
| --- | --- |
| Left arrow — LEFT | Move one column left; hold to repeat. |
| Counter-clockwise arrow — TURN L | Rotate 90 degrees counter-clockwise. |
| Down arrow — DOWN | Move down one row; hold to repeat. |
| Double down arrow — DROP | Immediately drop and lock at the landing outline. |
| Clockwise arrow — TURN R | Rotate 90 degrees clockwise. |
| Right arrow — RIGHT | Move one column right; hold to repeat. |

Each button occupies its own 80-pixel lane, with a 74 x 43 pixel visible touch surface. Rotation and
hard drop execute only once per tap. During a row-clear animation, gameplay controls do not move a
piece; PAUSE still works. Press **PAUSE** to stop time and **RESUME** to continue.

The eight pieces are shuffled in a bag; the preview shows the next two pieces. Rotation tries
bounded wall/floor offsets when the rotated shape would collide. A resting piece locks after 350 ms,
with up to eight grounded movement/rotation resets. Holding DOWN scores one point per row; hard drop
scores two points per row traversed.

A clear of N rows awards `(150 × N² + 50 × (chain - 1)) × level` points. Consecutive clearing locks
increase the row chain (up to 99); locks which clear no rows reset it. Every six cleared rows
increases the level, up to level 15. The initial gravity interval is 820 ms and decreases by 50 ms
per level to 120 ms. Score and best are capped at 9,999,999.

## Test procedure

### Hardware checklist

| Test | Expected result |
| --- | --- |
| Startup | Complete landscape layout, three panels and six equally spaced arrows. |
| Play and pause | PLAY starts; PAUSE freezes movement and clear animation; RESUME continues. |
| Translation | LEFT and RIGHT move within the well; holding repeats. |
| Rotation | TURN L and TURN R rotate in opposite directions; blocked rotations are rejected. |
| Drop | DOWN repeats while held; DROP locks exactly at the displayed landing outline. |
| Preview | The first preview becomes the incoming piece; both previews update. |
| Row clearance | A bright animated sweep precedes collapse; score/rows/chain update. |
| Level and game over | Every six rows increases level until the cap; a blocked spawn ends the game. |
| Replay | Board and score reset, session best remains. |
| Touch fault | A failed GT911 read suppresses the interrupted gesture and retries input. |
| Memory and drawing | No corrupted pixels, trails, clipping or misplaced touch zones. |

### Native tests

Run without ESP-IDF or hardware using a native C compiler:

```sh
./build.zsh --host-test
./build.zsh --balanced-release --host-test
```

Tests cover rotations, shuffle-bag and preview ordering, walls and collisions, drop scoring,
animated clears, row chains, level calculation, gravity and pause timing, game-over/replay, RGB565
buffer bounds and 50,000 simulated gameplay steps. Native tests do not exercise the LVGL widgets,
ESP-IDF compilation, physical display or touch controller.

## Troubleshooting

- **Blank display:** inspect the serial monitor, verify board/panel profiles and confirm the core
  LVGL component is installed.
- **Missing fresh-report API:** update the core touch component to the version used by the SD-card
  recovery application.
- **Missing LVGL font or canvas:** use the supplied SDK defaults or a fresh profile-specific build
  directory; cached configurations can retain earlier settings.
- **Touch unresponsive:** confirm the GT911 profile and connection. A failed read cancels the
  interrupted gesture until a fresh release is seen.
- **Low memory:** the canvas buffers require PSRAM; confirm it is enabled and available. No
  per-piece LVGL object or pixel allocation is needed.

## Licence

GPL-3.0-or-later.

This is a development and hardware test application, not production-grade firmware.

No assets, levels, branding or music from an existing commercial game are used.
