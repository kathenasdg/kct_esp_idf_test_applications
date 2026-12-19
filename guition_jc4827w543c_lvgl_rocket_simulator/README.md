# KCT Framework by Kathenas — LVGL Rocket Simulator

An educational LVGL simulation of fictional rocket fueling, launch, boost and vertical flight.

## Purpose

Exercise LVGL telemetry, imagery, controls and time-driven numerical simulation using physical units
and simplified real-world flight equations.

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

- Main and booster propellant, countdown, powered flight, coast, descent and impact.
- Optional booster arming/firing and separation; changing vehicle mass.
- Altitude-dependent gravity and atmospheric density, drag, thrust and propellant depletion.
- Altitude, velocity, signed coordinate acceleration, mass, thrust, thrust-to-weight ratio, mission
  time, dynamic pressure and peak readings.
- 20 ms fixed simulation steps at eight times real time during flight.

## Requirements

- ESP-IDF 6.1.1 development environment.
- Compatible KCT Framework Core Components and Guition board profiles.
- Guition JC4827W543C and a USB connection for flashing.
- Core LVGL system and its managed LVGL dependency.

Keep both repositories in the same parent directory using their normal checkout names:

```text
kct_esp_idf_core_components/
kct_esp_idf_test_applications/
    guition_jc4827w543c_lvgl_rocket_simulator/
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

1. Press **FUEL** and wait until the vehicle is READY.
2. Use **BOOST** to arm the booster, or **DISARM** to leave it unarmed.
3. Press **FIRE** to begin the three-second countdown. **CANCEL** aborts the countdown.
4. During powered flight, BOOST can activate an available unspent booster.
5. Monitor ascent, booster separation where applicable, coast, descent and impact. **RESET** returns
   the simulator to its initial state.

The physics model uses SI units, log-linear interpolation of density samples from the 1976 U.S.
Standard Atmosphere (with extrapolation above 150 km), altitude-dependent gravity and quadratic
aerodynamic drag. Propellant consumption changes mass; boost separation discards booster dry mass.
Coordinate acceleration is not felt g-load. The model is one-dimensional, vertical and fictional: it
does not simulate orbital insertion, guidance, lateral flight or a controlled landing. It is not a
design, engineering certification or real launch planning tool.

## Test procedure

### Hardware checklist

| Test | Expected result |
| --- | --- |
| Fuel | Propellant levels increase to READY; invalid commands are rejected. |
| Countdown | FIRE starts countdown; CANCEL returns to ready state. |
| Unboosted flight | Powered flight progresses to coast, descent and impact. |
| Boosted flight | Armed/activated booster changes thrust, fuel, mass and trajectory. |
| Reset | Initial telemetry and phase are restored. |
| Readouts | Values change consistently; peak altitude and dynamic pressure are retained until reset. |

### Native tests

Run independently of the device and ESP-IDF using a native C compiler:

```sh
./build.zsh --host-test
./build.zsh --balanced-release --host-test
```

Native tests exercise the simplified atmosphere and gravity, command gating, countdown, boosted and
unboosted trajectories, mass/fuel bounds and fixed-step timing.

Native tests do not establish firmware build success, real display behaviour or physical hardware
performance. Run the hardware checklist separately.

## Troubleshooting

- **Build fails:** confirm the ESP-IDF export environment, sibling repository layout and selected
  build profile.
- **Blank or incorrect display:** inspect the serial monitor and confirm the board profile, panel
  controller and power supply.
- **No launch:** ensure fueling completes and the vehicle is READY.
- **Unexpected trajectory:** check booster state and the fictional model assumptions.

## Licence

GPL-3.0-or-later.

Developer: Philip Wyett, Kathenas.

This is a development and hardware test application, not production-grade firmware.
