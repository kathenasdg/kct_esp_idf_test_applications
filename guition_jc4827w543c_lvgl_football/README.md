# Guition JC4827W543C LVGL football

This independent ESP-IDF test application recreates the original bouncing-football test with LVGL 9.6. It does not replace the original application or require changes to the core components.

## Installation and build

Extract this directory into `kct_esp_idf_test_applications`. Keep the core components repository next to the applications repository:

```text
armageddon/
├── kct_esp_idf_core_components/
└── kct_esp_idf_test_applications/
    ├── guition_jc4827w543c_football/
    └── guition_jc4827w543c_lvgl_football/
```

Use the existing core components, including `kct_device_session`, `kct_lvgl_system` (LVGL ^9.6.0), `kct_timers` and the Guition board profiles. ESP-IDF Component Manager fetches the managed dependencies on the first build. The application uses the same ESP32-S3 target and board profiles as the original test. The optional SD card is not mounted.

From an ESP-IDF shell, inside `guition_jc4827w543c_lvgl_football`:

```sh
./build.zsh --build-only
./build.zsh --port /dev/cu.usbmodemXXXX --monitor
```

Replace the example port with the correct port for your board. Without `--port`, the script requires exactly one USB serial device. Flashing replaces the existing firmware; the script asks for confirmation. Use `chmod +x build.zsh` if the archive extractor does not preserve permissions.

To run the native physics tests without ESP-IDF or a board:

```sh
./build.zsh --host-test
```

## On-screen controls

The 480 x 272 display starts with one football. The green stripes, original 33 x 33 pixel football, and positions of the FPS, BALLS, minus and plus panels are retained. Tap + to add a ball or - to remove the newest one. The range is 0 to 32. The buttons disable at the limits; holding or dragging a finger does not repeat the action. Balls bounce against the screen edges and each other, and pass behind the controls. The FPS counter measures completed LVGL refreshes rather than the animation timer frequency.

## Implementation

- `kct_guition_lvgl_football.c` owns the device session and LVGL system. It creates LVGL image objects, pitch stripes, labels and buttons. Only the LVGL owner task changes widgets or reads touch.
- `kct_guition_football_scene.c` retains the original deterministic spawning, fixed-point movement, wall reflections, elastic collision solver and adaptive physics steps. The old software renderer, tile tracking, custom glyphs, hit testing and FPS accounting are removed.
- `kct_guition_football_sprite.c` contains the original football converted to a transparent ARGB8888 LVGL image. All ball objects share the same 4,356-byte read-only image in flash; no per-ball pixel buffer is allocated.
- The animation uses a 16 ms LVGL timer and actual elapsed microseconds. The original 100 ms cap prevents a large catch-up after a stall. `kct_timers` uses an ESP Timer alarm to sleep until LVGL's next processing deadline. No extra application worker task or dedicated GPTimer is needed.
- Touch uses the device session, with a non-destructive GT911 data-ready read to distinguish an absent report from a finger release. A failed read retains the last contact state and logs changes in communication status. Only a new contact can activate a button.
- `kct_lvgl_system_fps_meter` counts refreshes after successful drawing and flush completion. Idle refreshes do not count; a changed FPS label may itself cause one refresh.

## Memory and hardware checks

The application no longer allocates its own 15,360-byte RGB565 tile buffer. LVGL owns the partial RGB565 drawing buffer, which prefers PSRAM through `KCT_LVGL_INTERNAL_FIRST=OFF`. The default core resource setting is 16 KiB, rounded down to whole rows; the startup log reports the actual size and location. Larger ordinary allocations prefer PSRAM, with 32 KiB of internal memory reserved for DMA and other internal-only uses. Small physics and UI state remains in normal memory. The existing QSPI DMA buffers remain internal. This is not a claim of reduced total RAM compared with the original renderer: LVGL adds widget, style and rendering overhead.

Synchronous flushes are used. The device session outlives LVGL, and the animation timer is removed before LVGL cleanup. The firmware stops and reports graphics or timer errors. Touch communication errors are logged and retried on the next LVGL input read.

After building, check that the displayed sprite has transparent corners, balls leave no trails, the FPS count changes with load, and a held touch adds only one ball. Exercise both count limits, remove all balls, then add them again. Compare FPS and available internal RAM/PSRAM with the original application before drawing conclusions about performance.

## Verification

The native physics tests include the original boundary, collision, spawning and 20,000-step 32-ball stress tests, plus count-limit and idle-state checks. They were run with GCC and Clang. Actual ESP-IDF compilation, LVGL rendering, touch behaviour and hardware performance have not been verified on the board.

Source licence: GPL-3.0-or-later, matching the original football test.
