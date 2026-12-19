# KCT Framework by Kathenas — LVGL SD Card Lab

An LVGL microSD mount/unmount and text write/read-back test.

## Purpose

Exercise the KCT storage facade, filesystem state, asynchronous operations and display/touch
recovery through repeated safe card removal and reinsertion.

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
| Storage | microSD over SPI3 |

## Features

- Manual mounting and unmounting of FAT-formatted microSD cards, without auto-formatting.
- Six distinct text write/read-back fixtures (32 bytes through 64 KiB).
- Per-test status, byte count, elapsed time and error messages.
- A single storage worker; LVGL remains owned by the main task.
- Cleanup retry after I/O errors and recovery from reported touch/display faults.

## Requirements

- ESP-IDF 6.1.1 development environment.
- Compatible KCT Framework Core Components and Guition board profiles.
- Guition JC4827W543C and a USB connection for flashing.
- Core components providing the SD-card text facade, active-peripheral pin-claim check and GT911
  fresh-report API.
- A spare compatible FAT-formatted microSD card (the six named test files will be overwritten).
- Core LVGL system and its managed LVGL dependency.

Keep both repositories in the same parent directory using their normal checkout names:

```text
kct_esp_idf_core_components/
kct_esp_idf_test_applications/
    guition_jc4827w543c_lvgl_sdcard_test/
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

## Flashing and running

```sh
./build.zsh --port /dev/cu.usbmodemXXXX --monitor
```

Replace the example port with the actual device port. Confirm the correct board before flashing, as
this replaces the installed firmware. The script requests confirmation unless `--yes` is supplied.
Add `--balanced-release` to flash that profile instead of debug.

The dashboard starts in the unmounted state, even if no card is inserted.

## Operation

1. Start the device; the screen is available with or without a microSD card fitted. Storage starts
   unmounted.
2. While unmounted, insert a compatible FAT-formatted microSD card. Press **MOUNT**. The app uses
   the board's YAML-selected SPI3 wiring and mounts the filesystem at `/sdcard`. No automatic
   formatting is performed.
3. Press any one of the six write-test buttons. The selected test writes a distinct ASCII text
   pattern, closes the file, opens it for reading and compares every byte with the expected text.
   The status changes from BUSY to PASS or FAIL. The footer shows the latest filename, verified
   byte count and elapsed milliseconds, or the failing stage and ESP-IDF error. PASS is a read-back
   comparison, not a sudden-power-loss durability guarantee.
4. Repeat as required, or run all six tests. The counter reflects the most recent result of each
   test, not the number of button presses.
5. Press **UNMOUNT**. Wait for the successful "Safe to remove" message before removing the card. If
   cleanup fails, a RETRY button permits another cleanup attempt. Do not remove the card while any
   operation is pending, mounted, or cleanup is required.

**Use a spare test card.** The tests deliberately create or overwrite the six named files in the
filesystem root, with no warning prompt on each write. They do not intentionally change any other
file and never format the card. Files are left on the card after unmounting so they can be inspected
on a computer. The mount indicator is logical filesystem state, not a hardware card-presence sensor.
Hot removal of a mounted card is not safe and can corrupt the filesystem; there is no card-detect
GPIO in the selected profile. If an I/O error occurs, the tester prevents further writes to the old
filesystem and offers RETRY to clean it up before a new MOUNT.

### Write tests

| Button | Filename | Exact text bytes | Distinct text pattern |
| --- | --- | ---: | --- |
| 32 B | `KCTSD01.TXT` | 32 | Hello SD card |
| 128 B | `KCTSD02.TXT` | 128 | Sunrise over the hills |
| 512 B | `KCTSD03.TXT` | 512 | River follows the valley |
| 2 KiB | `KCTSD04.TXT` | 2,048 | Stars light the sky |
| 8 KiB | `KCTSD05.TXT` | 8,192 | Waves roll onto shore |
| 64 KiB | `KCTSD06.TXT` | 65,536 | Forest wakes at dawn |

Each fixture contains its own numbered, newline-terminated ASCII sentence, repeated and truncated to
the exact size. The in-memory C-string terminator is not written to disk. The 512-byte and larger
tests exercise multi-sector file data; 64 KiB exercises the current KCT text API's upper limit.
These are application-level file sizes, not direct physical-sector operations. The total file
payload after all six tests is 76,448 bytes.

The display uses SPI2, and SD uses SPI3. The application validates the profile identities, panel
geometry and active pin claims before startup. A single FreeRTOS storage worker owns the SD
controller; LVGL runs only in the main task. At most one operation is outstanding. The panel
remains usable for rendering while the worker is busy, but all eight action buttons are disabled
until the operation finishes. No other task accesses the storage instance. A failed write or read
returns an error without silently declaring a pass and requires cleanup and a new mount when the
filesystem or SPI bus remains owned. A comparison mismatch alone means FAIL but does not invalidate
the mount. A failed mount or unmount that leaves resources owned also requires cleanup before the
next mount or write. Test results are reset on mount/unmount attempts and invalidated when an I/O
failure invalidates a mount.

### Removal and reinsertion recovery

The GUI continues processing even if a GT911 touch read fails temporarily. The input callback does
not set the framework's sticky graphics error on a touch failure, and a fault-induced pointer
release cannot activate a button. An interrupted touch must be released before it can issue another
request.

After touch communication recovers, the main task reasserts the backlight and repaints the
dashboard. A failed synchronous display flush is retried with a complete repaint; after three failed
transfers/repaints or eight consecutive touch-read failures the application retries initialising the
display and touch session, including cleanup if necessary. This does not stop the SD worker, discard
an outstanding request, or unmount storage. The existing card state, test status and last operation
message are restored. While unmounted and idle, the backlight is reasserted and the screen repainted
every two seconds without accessing the SD bus.

This is software recovery from reported controller or filesystem errors. It cannot prevent
supply-voltage dips or hardware resets on card insertion and it cannot detect a silently failed
panel with no reported bus error. If the MCU reboots or the display still blanks, capture the serial
log through the removal/reinsertion sequence using `./build.zsh --port PORT --monitor` when
flashing, or `idf.py -B .build -p PORT monitor` for an already-flashed debug build. Use the actual
port and profile's build directory. Do not disable brownout protection.

## Test procedure

### Hardware checklist

| Test | Expected result |
| --- | --- |
| No card at boot | MOUNT fails without stopping the display; insert a FAT card while unmounted and retry. |
| Six write tests | After mounting, all six buttons are enabled; each reports PASS and the expected byte count, including 64 KiB. |
| Repeat a test | The file is replaced, not appended. |
| Busy state | Only one request is accepted. |
| Safe removal/reinsertion | UNMOUNT; writes are disabled. Wait for Safe to remove, remove, wait, reinsert, MOUNT; confirm the GUI remains usable and repeat at least ten times. |
| Error recovery | If an I/O failure occurs, RETRY cleanup enables MOUNT; do not remove during a write. |
| File inspection | Inspect the six files on a computer for their exact lengths and distinct ASCII contents. |
| Full/write-protected card | Where supported, errors appear without a false PASS or automatic formatting. |

### Native tests

Run independently of the device and ESP-IDF using a native C compiler and the sibling core
repository's `unit_tests/mocks`:

```sh
./build.zsh --host-test
./build.zsh --balanced-release --host-test
```

Host tests cover fixture sizes and unique content, state gating, every successful
write/read/compare, mount failure, retained-bus cleanup, unmount retry, write/read errors requiring
cleanup, short or corrupt read-back and worker shutdown operations using a fake KCT storage facade.
They also cover 50 simulated missing-card/mount/write/unmount cycles, transient touch and
display-fault recovery, repeated faults that request a controller restart, and suppression of
interrupted contacts. These tests exercise the shared recovery policy, not LVGL, FAT, SPI or
physical hardware.

Set `KCT_CORE_TEST_ROOT` if the core repository used by the native tests is at a different location.

Native tests do not establish firmware build success, real display behaviour or physical hardware
performance. Run the hardware checklist separately.

## Troubleshooting

- **Build fails:** confirm the ESP-IDF export environment, sibling repository layout and selected
  build profile.
- **Blank or incorrect display:** inspect the serial monitor and confirm the board profile, panel
  controller and power supply.
- **Mount or I/O failure:** check the card format and follow RETRY cleanup before mounting again.
- **Display blanks during reinsertion:** capture the complete serial log through the
  removal/reinsertion sequence; see recovery above. Do not disable brownout protection.

## Licence

GPL-3.0-or-later.

Developer: Philip Wyett, Kathenas.

This is a development and hardware test application, not production-grade firmware.
