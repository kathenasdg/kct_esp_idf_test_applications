# Kathenas Internal Read Me

Repository: KCT Framework Test Applications.

Default branch: production

A selection of applications to help us test the core KCT framework components. These applications
will change often, but the `production` branch will where possible always work with the core
components `production` branch.

Applications here are not intended to be production grade, just testers and for in most part
educational purposes. File bugs against the applications by all means, as we do wish them to be
of the highest quality for developers, hobbyists and the curious user.

## Device profile

All applications use [the Guition configuration](cmake/kct_guition_device_profile.cmake) to set
`KCT_DEVICE_PROFILE` to `guition_jc4827w543c` before ESP-IDF loads the components. Use a sibling
`kct_esp_idf_core_components` checkout with `kct_device_configuration/devices/guition_jc4827w543c.yaml`.
When upgrading, rerun the application build script to reconfigure the selected build directory.
The shared configuration clears the old display and MCU profile cache entries automatically.

## Test applications

Each application has a README covering purpose, hardware, requirements, build profiles, operation,
testing and troubleshooting.

| Application | Description |
| --- | --- |
| [Coconut Shy](guition_jc4827w543c_coconut_shy/README.md) | A touchscreen fairground game using the KCT native RGB565 renderer. |
| [Football](guition_jc4827w543c_football/README.md) | A native RGB565 bouncing-football graphics and physics test. |
| [GUI Desktop](guition_jc4827w543c_gui_desktop/README.md) | A desktop-style touchscreen widget demonstration using the native KCT renderer. |
| [Invasion](guition_jc4827w543c_invasion/README.md) | An arcade-style touchscreen alien invasion game with native RGB565 graphics. |
| [LVGL Colour Test Card](guition_jc4827w543c_lvgl_colour_test_card/README.md) | A static, pixel-accurate LVGL display diagnostic for the Guition JC4827W543C. |
| [LVGL Desktop](guition_jc4827w543c_lvgl_desktop/README.md) | An LVGL desktop-style demonstration of graphical widgets on the Guition display. |
| [LVGL Escapism](guition_jc4827w543c_lvgl_escapism/README.md) | An original colourful brick-breaking arcade game with four nebula sectors and full-width paddle steering. |
| [LVGL Football](guition_jc4827w543c_lvgl_football/README.md) | An independent LVGL version of the native bouncing-football test. |
| [LVGL Prism Drop](guition_jc4827w543c_lvgl_prism_drop/README.md) | An original falling-block puzzle with mixed crystal pieces, colourful UI, animated row clears and evenly spaced touch arrows. |
| [LVGL Rocket Simulator](guition_jc4827w543c_lvgl_rocket_simulator/README.md) | An educational LVGL simulation of fictional rocket fueling, launch, boost and vertical flight. |
| [LVGL Satellite Blaster](guition_jc4827w543c_lvgl_satellite_blaster/README.md) | A colourful arcade game with multi-touch controls and sound effects. Pilot a spaceship and destroy 70 derelict satellites across five increasingly difficult levels. |
| [LVGL SD Card Lab](guition_jc4827w543c_lvgl_sdcard_test/README.md) | An LVGL microSD mount/unmount and text write/read-back test. |
| [LVGL RF Observatory](guition_jc4827w543c_lvgl_wireless_monitor/README.md) | An LVGL dashboard for Wi-Fi and ESP-NOW discovery, with Bluetooth frequency reference grids. |
| [LVGL Witch Pumpkin Shy](guition_jc4827w543c_lvgl_witch_pumpkin_shy/README.md) | A Halloween-themed LVGL aiming game in which a witch casts lightning at pumpkins. |
| [Penalty Shootout](guition_jc4827w543c_penalty_shootout/README.md) | A two-player touchscreen penalty shootout rendered in native RGB565. |
| [Pongo](guition_jc4827w543c_pongo/README.md) | A touchscreen paddle-and-ball game against a computer-controlled opponent. |
| [RGB Lines](guition_jc4827w543c_rgb_lines/README.md) | A static display transport diagnostic that draws repeating red, green and blue stripes. |
| [Slalom](guition_jc4827w543c_slalom/README.md) | A touchscreen downhill skiing game rendered with the native KCT graphics path. |

Debug is the default build profile; balanced release is optional. The repository's `build_all.zsh`
discovers all applications. See each README for individual build and hardware test instructions.

## Support

Releases of the KCT Framework comes in a few forms.

- `production` branch - Should build and be useable, but has developer support only and only in as
  much the developer has time to do so. No support of a product be that Free and Open Source
  Software (FOSS) or commercial will be entered into when based on the branch.
- `tags` and `releases` - Will be supported as much as I am able. These releases will be supported
  for a period of one year unless marked as a Long Term Support (LTS) which will be supported for
  5 years from the date of release.
- Other support options will be entered into upon written agreement.

## Licence

GPL-3.0-or-later.

Developer: Philip Wyett, Kathenas.

This is a development and hardware test application, not production-grade firmware.
