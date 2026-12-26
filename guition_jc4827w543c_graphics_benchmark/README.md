# KCT Graphics Benchmark

Choose **LVGL** or **NON-LVGL** on the Guition JC4827W543C touchscreen. Each tap and release starts
a separate four-minute test. Both buttons are available again on the results screen, so you can
compare paths without flashing again.

**Rapid colour changes and flashing patterns.** Avoid viewing the test if you are sensitive to
flashing light.

![Renderer selection](review/view-0.png)

## Workload

| Elapsed time | Full-screen workload |
| --- | --- |
| 0–60 s | 120 × 68 grid of random 4 × 4 pixel blocks |
| 60–180 s | 68 horizontal lines, each 480 × 4 pixels |
| 180–240 s | 48 filled circles, triangles, diamonds and squares in random sizes, positions and colours per frame |

![Blocks](review/view-1.png)
![Lines](review/view-2.png)
![Shapes](review/view-3.png)

Both paths start each phase with the same deterministic pseudo-random sequence. The first two phases
shuffle all 65,536 RGB565 values before repeating any colour. Blocks hidden by the top-left 128 × 24
FPS overlay do not consume colours. Lines continue behind it and remain visible to its right. The
first complete pass takes 9 block frames and 964 line frames. The line phase needs about 8.04 FPS to
finish a pass. **INCOMPLETE PALETTE** means the measured frame count was too low for either pass.
Timing stays fixed.

## Results

![Example result with simulated numbers](review/view-4.png)

The illustrations use simulated FPS values. The live FPS counter updates roughly every half second.
After one unmeasured warm-up frame the KCT microsecond timer starts. A frame belongs to the phase in
which it starts. The application waits for the final transfer to complete before counting the frame.
A write crossing the 240-second deadline drains before the results appear and is excluded from the
count. The overall average is the number of completed frames divided by 240 seconds. The three phase
rates use their respective elapsed times. The serial console also reports frame counts and the
overall rate. A failed transfer aborts the run.

The metric includes pattern generation, overlay, presentation and QSPI transfer. It measures
software throughput, not physical panel scanout. The non-LVGL path writes packed RGB565 frames
through the KCT display driver. The LVGL path presents the same pixels through an LVGL RGB565
canvas, invalidation, immediate refresh and KCT partial flushes. This isolates presentation
overhead. It does not compare individual LVGL drawing primitives. The menu uses the native path.
LVGL is initialised only for LVGL runs and released before returning to the menu.

## Build and run

Use ESP-IDF 6.1.1, an ESP32-S3 Guition JC4827W543C with octal PSRAM, a 480 × 272 NV3041A QSPI
display and GT911 touch. Keep the matching `kct_esp_idf_core_components` repository beside
`kct_esp_idf_test_applications`. The ZIP includes the shared scripts and CMake helper for a separate
checkout. In an existing repository copy just the application directory, or apply the Git
patch from the repository root to also update its application table.

Source the ESP-IDF environment and run from this directory.

```zsh
./build.zsh --build-only
./build.zsh --balanced-release --build-only
./build.zsh --balanced-release --port /dev/cu.YOUR_PORT --monitor
```

Replace the port with your board's actual serial port. Debug is the default. Balanced release
compiles the pattern generator and native host checks with `-O3`. Use balanced release for
throughput measurements and compare both paths on the same firmware. The project requests the speed
profile for graphics, 240 MHz CPU operation and two reusable QSPI DMA buffers. It falls back to
ordinary transfers on insufficient DMA memory. Reconfigure existing builds to pick up the new
transfer limits.

## Throughput and memory

On a dual-core board, a worker on core 1 renders one frame ahead while the owner task presents the
previous frame. Only the owner accesses LVGL and the display. Two 261,120-byte PSRAM frames are
allocated at startup, plus a 5,120-byte worker stack and queue resources. The console identifies the
active path. If the extra resources are unavailable the benchmark runs with one frame on the owner
task. Compare results using the same path.

The worker finishes before either frame is reused. At a phase boundary a speculative frame from the
previous phase is discarded. The next phase starts at index zero. The FPS overlay can trail its
sample by one additional frame. The first measured frame is generated after the clock starts.

LVGL requests two 16-row internal DMA buffers of 15,360 bytes each. The KCT async flush path
overlaps strip rendering with transfer and drains the last strip before timestamping each frame.
KCT can fall back to a flush task or synchronous writes. Native mode retains the queued KCT QSPI
path. No panel clock override is used. A one-tick yield at each FPS update allows idle processing.

## Native checks

```zsh
./build.zsh --host-test
./build.zsh --balanced-release --host-test
```

These tests verify both palettes, block and line dimensions, touch hit areas, simulated timing and
deadline accounting, reference frame hashes and buffer guards. On hardware check that each button
starts the correct path, both runs complete, the overlay updates and the result screen supports
switching paths repeatedly.

## Licence

GPL-3.0-or-later.

Developer: Philip Wyett, Kathenas.

This is a development and hardware test application, not production-grade firmware.
