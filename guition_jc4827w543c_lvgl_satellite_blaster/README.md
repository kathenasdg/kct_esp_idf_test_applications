# Satellite Blaster

Pilot an orbital cleanup ship through five sectors. Shoot derelict satellites before they reach you.
The flight model uses inertia, drag and a wrapping playfield. Satellites track your position and
spin as they approach.

![Violet Rim playfield](review/layout.png)

The layout illustration uses a [staged RGB565 scene](review/violet-rim.png) from the game. The
status strip and buttons approximate the LVGL fonts and gradients on the device.

## Controls

Tap **Launch** and use the round controls at the screen edges.

| Location | Control | Action |
| --- | --- | --- |
| Bottom left | LEFT | Rotate anticlockwise |
| Above LEFT | FWD | Accelerate along the nose |
| Bottom right | RIGHT | Rotate clockwise |
| Above RIGHT | REV | Apply reverse thrust without changing aim |
| Bottom centre | FIRE | Shoot repeatedly along the dotted sight line |
| Top left | MUTE / UNMUTE | Tap once to toggle sound |

Combine steering, thrust and fire with separate fingers. Release thrust to coast. The ship and shots
wrap at the illuminated corners of the arena. Tap **Pause** in the upper right to suspend play and
**Resume** to continue.

Each level starts with three shield points. A collision costs one point and gives 1.3 seconds of
protection. Collisions remove incoming satellites without scoring, so replacements arrive until you
reach the shooting quota. Losing all shields ends the run. Tap **Next level** between sectors.
**Retry** and **Play again** start a new run from level one.

| Sector | Approach | Targets | Speed (pixels/s) | Maximum simultaneous | Points per hit |
| --- | --- | ---: | ---: | ---: | ---: |
| 1. Azure Belt | Paired side rails | 6 | 32 | 3 | 100 |
| 2. Coral Arc | Alternating polar gates | 10 | 42 | 4 | 200 |
| 3. Jade Drift | Corner pairs | 14 | 53 | 5 | 300 |
| 4. Violet Rim | Marching perimeter | 18 | 65 | 6 | 400 |
| 5. Solar Edge | Three-lane fan | 22 | 78 | 7 | 500 |

The full mission awards 25,000 points for 70 targets.

## Installation

Use the Guition JC4827W543C ESP32-S3 N4R8 with the NV3041A 480 × 272 QSPI panel, GT911 touch
controller and octal PSRAM. The application uses the KCT device session, timers and LVGL 9
integration. It needs no network or SD card.

For an existing test repository with the visible build paths update, copy only this application
folder into kct_esp_idf_test_applications. The existing build_all.zsh discovers it automatically.
For a separate review checkout, extract the entire ZIP into a new kct_esp_idf_test_applications
directory. The included scripts/ and cmake/ files supply the shared build helpers. Keep
kct_esp_idf_core_components alongside that directory. The core repository and ESP-IDF are external
prerequisites.

## Building

From this application directory, source the ESP-IDF 6.1.1 environment and run one of the following
commands.

```zsh
./build.zsh --build-only
./build.zsh --balanced-release --build-only
./build.zsh --port /dev/cu.YOUR_PORT --monitor
```

Replace the sample serial device with the actual port. The last command flashes the debug firmware
after confirmation. Each profile has a separate sdkconfig inside build/ or build-release/. Component
Manager resolves LVGL through KCT.

## Native checks

With Zsh and a C17 compiler, run both profiles without a device or ESP-IDF.

```zsh
./build.zsh --host-test
./build.zsh --balanced-release --host-test
```

Tests cover button hit areas, combined inputs, audio, mute, loss, pause, all five sectors, scores,
replay, screen wrapping and guarded render buffers. On the board also verify simultaneous touches,
speaker output, mute, pause, frame pacing and the end screens.

## Implementation

The LVGL timer schedules rendering every 33 ms. The simulation uses fixed 10 ms steps and caps
elapsed time at 100 ms per callback. The canvas and cached sky together reserve 460,800 bytes in
PSRAM. No per-frame sprite allocation is required. The ship, satellite arrays, planet, stars and
particle effects are generated in C. The five approach patterns and artwork were designed for this
game. Scores last for the current run.

A separate KCT audio task streams 44.1 kHz, 16-bit stereo samples. The synthesizer generates engine
hum, laser sweeps, impact noise and three-note cues without audio files. Pause silences playback.
Mute lasts until toggled or the board restarts. If audio setup fails, the button shows **NO SND**
and the game remains playable.

## Licence

GPL-3.0-or-later.

Developer: Philip Wyett, Kathenas.

This is a development and hardware test application, not production-grade firmware.
