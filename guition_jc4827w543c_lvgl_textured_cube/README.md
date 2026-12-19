# LVGL Textured Cube

An interactive 3D graphics and touch test for the Guition JC4827W543C, using the KCT Framework LVGL
integration. Each of the six cube faces uses the same Kathenas emblem supplied in
`assets/avatar_gold_text_black_background.webp`.

## Hardware and requirements

- Guition JC4827W543C, ESP32-S3-WROOM-1-N4R8, 480 × 272 NV3041A QSPI display and GT911 capacitive
  touch controller.
- ESP-IDF and the KCT Framework core components in the sibling `kct_esp_idf_core_components`
  repository. The core LVGL component supplies LVGL 9 and the frame-rate meter.
- PSRAM enabled. No SD card, networking, audio, or external graphics engine is needed.

## Build and run

Source ESP-IDF's `export.sh`, then run the following from this application directory:

```sh
./build.zsh --build-only
./build.zsh --balanced-release --build-only
```

Debug (`-Og -g`) is the default; balanced release (`-O2 -g`) is optional. The profiles use separate
`.build` and `.build-release` directories and SDK configurations. To build and flash the verified
connected board:

```sh
./build.zsh --port /dev/cu.usbmodemXXXX --monitor
```

Replace the serial port with the correct one for your board. Confirm the flash prompt before
proceeding. Use `--balanced-release` to flash that profile instead.

## Controls and display

- The bottom slider rotates left/right around the vertical axis (yaw).
- The right-hand vertical slider rotates up/down around the horizontal axis (pitch).
- Both sliders span −180° to +180°. The cube starts at yaw +30° and pitch +24° so three faces are
  visible.
- The top-left FPS meter displays completed, rendered LVGL refreshes per second, sampled over at
  least one second. Empty refreshes and individual flush areas are not counted as frames. While the
  cube is stationary, FPS falls to zero or a small value because only the label and control state
  may need refreshing.

## Renderer and memory

The software renderer uses orthographic 3D projection and fixed-point geometry. Back-facing and
edge-on faces are culled, and visible faces are texture-mapped using affine coordinates at pixel
centres. A narrow internal outline separates the dark faces; the texture itself is not tinted.

| Resource | Size |
| --- | ---: |
| Shared 128 × 128 RGB565 texture in flash | 32,768 bytes |
| 208 × 208 RGB565 canvas in PSRAM | 86,528 bytes |
| Quarter-wave sine table in flash | 182 bytes |

LVGL and the KCT display driver have their own drawing buffers and object allocations, which are not
included in these figures. The application uses one canvas, two native LVGL sliders and five labels.
It does not allocate memory inside the renderer, render to a full-screen application framebuffer,
maintain a depth buffer, decode images at runtime, or redraw the cube while the angles are
unchanged. The canvas is released only after LVGL is deinitialised.

The original WebP is retained for reproducibility; only the generated RGB565 array is linked into
the firmware. To regenerate it:

```sh
python3 -m pip install Pillow
python3 tools/generate_texture.py
```

## Testing

The renderer can be tested on a host without ESP-IDF, LVGL or a connected Guition:

```sh
./build.zsh --host-test
./build.zsh --balanced-release --host-test
```

Tests cover all six face orientations, known texture samples, extreme and wrapped angles, full-angle
sweeps, silhouette continuity, null and short buffers, guard pixels, and the supplied texture.

For on-device verification, drag both sliders, pause with the controls at their midpoints and
extremes, and confirm all six faces show the emblem without mirroring. Confirm the FPS counter
updates during dragging and decreases when idle. Observe any touch or display errors in the serial
monitor.

## Troubleshooting

- Check the sibling core-components path and ESP-IDF environment if configuration fails.
- Use a fresh profile-specific build directory if changing LVGL or PSRAM settings.
- A startup `ESP_ERR_NO_MEM` can indicate insufficient available PSRAM for the canvas. This
  application does not fall back to consuming internal DMA RAM.
- An incompatible canvas row-stride configuration is rejected, rather than risking pixel accesses
  outside the canvas buffer.

## Licence

Application code: GPL-3.0-or-later.

Developer: Philip Wyett, Kathenas.

Original supplied Kathenas artwork is retained unchanged in the assets directory.

This is a development and hardware test application, not production-grade firmware.
