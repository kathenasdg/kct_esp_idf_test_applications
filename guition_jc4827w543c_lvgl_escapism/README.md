# KCT Framework by Kathenas — LVGL Escapism

An original, brightly coloured brick-breaking arcade game for the Guition JC4827W543C. Break the
crystal formations across four nebula sectors and keep the ball in play with the luminous paddle.

## Purpose

Exercise LVGL rendering, touch input, fixed-step motion, collision detection, particle effects and
low-latency partial display updates using the KCT Framework Core Components.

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

- Four original formations: Sunburst, Aurora, Mosaic and Supernova.
- Twelve jewel colours, reinforced bricks, and distinct nebula backdrops.
- Luminous paddle, fading ball trail, and animated coloured brick fragments.
- Full-width bottom touch steering area, with a thumb showing paddle position.
- Three lives, score, session best, sector progress, remaining bricks and chain bonus.
- Increasing ball speed, directional paddle rebounds, launch, pause, resume, next sector and replay.
- Fixed 5 ms game steps, independent of LVGL's animation/rendering rate.

The 448 x 192 RGB565 backdrop is generated in C and allocated once in external PSRAM
(172,032 bytes). It is redrawn only when the sector changes. Bricks, ball, paddle, trail and
fragments are pre-created LVGL objects; only changed objects are updated. LVGL owns the partial
drawing buffer and uses the KCT framework's synchronous QSPI transport. Model state is caller-owned
and does not allocate memory. Storage, audio and wireless radios are not started.

## Requirements

- ESP-IDF 6.1.1 development environment.
- Compatible KCT Framework Core Components, including the LVGL system (managed LVGL ^9.6.0), device
  session, timers and GT911 fresh-report API.
- Guition JC4827W543C and a USB connection for flashing.

Keep both repositories in the same parent directory:

```text
kct_esp_idf_core_components/
kct_esp_idf_test_applications/
    cmake/
    scripts/
    guition_jc4827w543c_lvgl_escapism/
```

If using the application ZIP, extract the application directory into the existing test applications
repository. Its shared CMake and build-profile scripts are required. The Git patch also adds the
application to the repository README index.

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

Each build uses its own SDK configuration. Use `--debug` to select debug explicitly. The
repository's `build_all.zsh` discovers this application automatically. The supplied defaults keep
the current archive's experimental 80 MHz QOUT flash and error-level ESP-IDF logging settings.
Change Log output in the selected profile's SDK configuration if additional diagnostics are
needed.

## Flashing and running

```sh
./build.zsh --port /dev/cu.usbmodemXXXX --monitor
```

Replace the example port with the actual device port. Confirm the correct board before flashing, as
flashing replaces the installed firmware. The script requests confirmation unless `--yes` is
supplied. Add `--balanced-release` to flash that profile instead of debug.

## Operation

1. Drag or tap the bottom **DRAG TO STEER** control to position the paddle. The ball rests above the
   paddle before a serve.
2. Press **LAUNCH** in the top-right corner. Keep the ball above the bottom of the field using the
   steering control. The paddle's movement is bounded; striking the ball near either end changes the
   return angle, and movement during impact also influences direction.
3. Hit the coloured bricks. A gold-rimmed brick has two remaining hit points; a white-rimmed brick
   has three. A damaged reinforced brick changes its rim to show its remaining strength.
4. Clear all bricks in a sector. Press **NEXT** to prepare the next sector, then LAUNCH. The
   remaining lives and score carry forward.
5. Press **PAUSE** to stop play and **RESUME** to continue. Missing the ball costs a life, then
   returns to the serve state if any remain.
6. Complete all four sectors, or lose all three lives. **REPLAY** starts another run. The best score
   remains only for the current powered session.

The steering strip covers 468 x 41 pixels along the bottom. The model uses conservative swept
bounding-square collisions at the brick faces to avoid tunnelling at its configured speeds. The ball
speed starts at 150 pixels per second, increases by 18 per sector and 1.2 per brick destroyed in
that sector, and is capped at 270 pixels per second. An elapsed-time stall contributes at most
100 ms to the simulation.

### Scoring

- Non-destructive hit on a reinforced brick: 15 times the sector number.
- Destroyed brick: 60 times the sector number, plus 10 for each preceding consecutive destruction
  since the last paddle return (chain up to 99).
- Sector clear: 500 times the sector number, in addition to the final hit.
- The chain resets on a paddle return or a lost life.
- Score and session best are bounded at 9,999,999.

## Test procedure

### Hardware checklist

| Test | Expected result |
| --- | --- |
| Startup | Complete 480 x 272 dashboard; Sunburst appears with three lives and a resting ball. |
| Steering | Tap and drag across the bottom strip; the paddle follows within its boundaries. |
| Launch and rebounds | The ball launches upwards, reflects from walls and returns at different paddle angles. |
| Brick hits | Colourful fragments appear; reinforced rims change on damage; destroyed bricks disappear. |
| Score and chain | Score rises on each hit; chain increases on destroyed bricks and resets on return. |
| Miss | One life is lost; remaining bricks persist and a new serve is offered. |
| Pause | Movement and active fragments freeze until RESUME. |
| Sector clear | NEXT loads the following original formation and retains the score and lives. |
| Completion and failure | REPLAY restores sector one, three lives and zero score while retaining session best. |
| Touch fault | A failed GT911 read suppresses the interrupted gesture and retries input. |
| Drawing | No persistent ball trails beyond the intended trail, clipped widgets or corrupted pixels. |

### Native tests

Run independently of the device and ESP-IDF with a native C compiler:

```sh
./build.zsh --host-test
./build.zsh --balanced-release --host-test
```

Tests cover all four formations, armour, bounded steering, fixed-step timing, pause, wall and paddle
collisions, side and bottom brick impacts, damage, chain scoring, sector transitions, lives, replay,
RGB565 backdrop bounds and 100,000 simulated gameplay steps. Native tests do not exercise LVGL
widgets, ESP-IDF compilation, panel transfer or physical touch input.

## Troubleshooting

- **Build fails:** confirm the sibling repositories, ESP-IDF export environment and LVGL managed
  dependency; use a clean build profile if SDK cache settings are stale.
- **Blank or incorrect display:** check the board, panel profile, PSRAM setting and serial monitor
  for reported errors.
- **Touch unresponsive:** verify the GT911 connection and use core components providing the
  fresh-report API. After a read error, the application suppresses the interrupted contact until a
  fresh release is seen.
- **Missing fonts or gradient/canvas widgets:** use the supplied SDK defaults with a clean
  profile-specific build directory.
- **No saved best after reset:** the high score deliberately lives in RAM, not on storage.

## Licence

GPL-3.0-or-later.

This is a development and hardware test application, not production-grade firmware.

No assets, levels, branding or music from an existing commercial game are used.
