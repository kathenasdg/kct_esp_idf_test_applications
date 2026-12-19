# KCT Framework by Kathenas — LVGL RF Observatory

An LVGL dashboard for Wi-Fi and ESP-NOW discovery, with Bluetooth frequency reference grids.

## Purpose

Test wireless discovery, bounded observation storage, RSSI presentation, frequency mapping and LVGL
navigation. This is protocol discovery rather than a spectrum analyser.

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
| Radio | 2.4 GHz Wi-Fi / ESP-NOW |

## Features

- Live passive Wi-Fi AP discovery and reception of delivered ESP-NOW packets.
- Device addresses, channels, centre frequencies and latest RSSI.
- Wi-Fi/ESP-NOW channel views, BLE and Classic reference frequency grids.
- Reserved signal-test menu for future implementations.
- Country-specific channel restrictions, bounded queues and expiry.

Bluetooth (including NimBLE) is disabled. The ESP32-S3 cannot monitor 5 GHz, 6 GHz or Bluetooth
Classic; BLE and Classic tabs have no live RSSI.

## Requirements

- ESP-IDF 6.1.1 development environment.
- Compatible KCT Framework Core Components and Guition board profiles.
- Guition JC4827W543C and a USB connection for flashing.
- Core LVGL system and its managed LVGL dependency.

Keep both repositories in the same parent directory using their normal checkout names:

```text
kct_esp_idf_core_components/
kct_esp_idf_test_applications/
    guition_jc4827w543c_lvgl_wireless_monitor/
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

The dashboard opens and supported discovery runs in the background.

## Operation

The top row selects Wi-Fi, ESP-NOW, BLE, Classic or Tests. All supported discovery
runs in the background. No sample devices or synthetic RSSI readings are shown.

- **Wi-Fi:** passive AP discovery, sorted by latest RSSI, with SSID, BSSID, primary channel and
  centre frequency. Hidden/unnamed APs may not reveal an SSID.
- **BLE:** all 40 logical channel frequencies are reference data only. Bluetooth is disabled in this
  firmware; no BLE scanning, address discovery or RSSI.
- **ESP-NOW:** source address, channel, centre frequency and RSSI from packets actually delivered to
  the ESP-NOW receive callback. This is not promiscuous capture of arbitrary devices' unicast or
  encrypted traffic. A cooperating ESP-NOW broadcaster on the listening channel is a useful hardware
  test source.
- **Classic:** all 79 BR/EDR channel centre frequencies (2402–2480 MHz in 1 MHz steps) are reference
  data only. ESP32-S3 has no Classic Bluetooth controller. An external Classic-capable receiver and
  an integration driver would be needed for actual Classic discovery; no external receiver is
  implemented here.
- **Tests:** four reserved menu tiles for future Wi-Fi, BLE, ESP-NOW and external Classic tests.
  There are no active test routines or test transmissions.

CHANNELS switches between device and frequency views for Wi-Fi and ESP-NOW. The Bluetooth tabs open
their reference grids directly. PREV/NEXT pages through the entire retained device list or channel
plan. The Wi-Fi/ESP-NOW grid includes channels 1–14 (2412–2472 MHz in 5 MHz steps, plus 2484 MHz for
channel 14). It shows the strongest latest observation and number of retained addresses per
channel, not RF occupancy, bandwidth, interference or continuous power. The BLE grid lists all 40
logical channels, with the primary advertising channels 37, 38 and 39 labelled ADV (2402, 2426 and
2480 MHz respectively). Per-channel BLE and Classic RSSI are unavailable and displayed as `-- dBm`.

Signal bars map -100 to -30 dBm linearly to display width; they are not percentages of RF power,
distances, or calibrated RF measurements. Green is >= -65 dBm, amber is >= -80 dBm, otherwise red.
RSSI depends on the receiving hardware and propagation environment. Unavailable/out-of-range RSSI
samples are ignored. Names are bounded printable ASCII (other bytes replaced by `?`), and rows show
up to 24 name characters. Each live protocol retains at most 64 recent addresses, with latest
observations replacing older ones, oldest-first eviction when full, and 45-second expiration. Queue
overflow is counted in the footer. Address counts are not guaranteed unique physical devices.

### Radio scheduling and regulatory configuration

ESP32-S3 has a single shared 2.4 GHz radio. It cannot monitor 5 GHz, 6 GHz or Classic Bluetooth.
This is protocol discovery, not a broadband spectrum analyser. Wi-Fi uses passive
all-enabled-channel scans with a requested 180 ms dwell per channel, then ESP-NOW visits each
permitted primary channel for 800 ms. The current ESP-NOW listening channel is shown between AP
scans. Bluetooth is disabled, so no Bluetooth coexistence scheduling is required. Channel
sweeping means reception is best-effort; packets and devices can be missed. The display updates
every 250 ms. All callbacks copy only bounded metadata into nonblocking queues, while one LVGL task
owns the observation model and UI.

The radio code uses the generated `CONFIG_KCT_WIRELESS_COUNTRY_CODE` if defined; otherwise it falls
back to country `01` (world-safe plan). Although `sdkconfig.defaults` contains the `01` setting,
this checkout does not include `main/Kconfig.projbuild` defining the symbol. Consequently, a normal
fresh configuration has no application-specific country-selection menu and uses the code's fallback.
Editing the defaults alone does not define a missing Kconfig symbol. To expose a country selector
again, restore a corresponding Kconfig definition as a separate firmware change.

The ESP-IDF driver validates the country code, and the channel sweep uses the returned plan. Confirm
the configured plan is appropriate for the location of operation. Channels outside that plan are
marked Disabled. No arbitrary country/channel restrictions are bypassed. The application does not
connect to APs, pair with Bluetooth devices, advertise, initiate active probe requests, send ESP-NOW
test packets, capture packet payloads, or store discovery history on disk. Normal controller/driver
activity is not equivalent to a certified RF-silent receiver. NVS is initialized without
automatically erasing existing data.

## Test procedure

### Hardware checklist

| Test | Expected result |
| --- | --- |
| Wi-Fi | Nearby 2.4 GHz APs are listed with channel, centre frequency and RSSI. |
| ESP-NOW | A cooperating broadcaster on an enabled listening channel may appear; sweep timing means reception is best-effort. |
| Channel views | Paging shows the complete retained list or reference channel plan; disallowed Wi-Fi channels are Disabled. |
| Bluetooth reference | BLE has 40 logical channels, Classic has 79; RSSI is unavailable. |
| Tests menu | Four reserved tiles appear; no test transmission or measurement is implemented. |
| Expiry and display | Recent observations refresh, stale observations disappear and paging remains responsive. |

### Native tests

Run independently of the device and ESP-IDF using a native C compiler:

```sh
./build.zsh --host-test
./build.zsh --balanced-release --host-test
```

The native test suite covers frequency mappings, display scaling, name sanitization, independent
live protocol tables, deduplication, ranking, capacity, expiration and clock wrap. It does not
exercise radio drivers or LVGL rendering.

Native tests do not establish firmware build success, real display behaviour or physical hardware
performance. Run the hardware checklist separately.

## Troubleshooting

- **Build fails:** confirm the ESP-IDF export environment, sibling repository layout and selected
  build profile.
- **Blank or incorrect display:** inspect the serial monitor and confirm the board profile, panel
  controller and power supply.
- **Old Bluetooth/NimBLE configuration:** disable Bluetooth in menuconfig or use a fresh build
  directory. CMake rejects configurations with `CONFIG_BT_ENABLED` set.

  ```sh
  KCT_HARDWARE_TEST_BUILD_DIR="$PWD/.build-no-bt" ./build.zsh --build-only
  ```

- **Missing country selection menu:** expected with this checkout. The radio uses `01` if the symbol
  is absent; a fresh build directory alone does not restore the missing Kconfig definition.
- **No ESP-NOW devices:** check that a cooperating transmitter uses an enabled channel; reception is
  not continuous on any one channel.

## References

- [Espressif Bluetooth architecture and chip support](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-guides/bt-architecture/overview.html)
- [ESP-IDF Wi-Fi API](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/network/esp_wifi.html)
- [ESP-IDF ESP-NOW API](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/network/esp_now.html)
- [ESP32-S3 RF coexistence](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-guides/coexist.html)
- [Bluetooth SIG LE primer](https://www.bluetooth.com/bluetooth-le-primer/)
- [Bluetooth SIG technology overview](https://www.bluetooth.com/learn-about-Bluetooth/tech-overview/)

## Licence

GPL-3.0-or-later.

Developer: Philip Wyett, Kathenas.

This is a development and hardware test application, not production-grade firmware.
