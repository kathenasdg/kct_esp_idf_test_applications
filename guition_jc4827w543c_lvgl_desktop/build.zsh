#!/bin/zsh
#
# File: build.zsh
#
# License: GPL-3.0-or-later
#

set -eu

script_directory=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
. "${script_directory}/../scripts/kct_build_profile.zsh"
kct_select_build_profile debug
serial_port=""
build_only=false
host_test=false
confirm_flash=true
monitor=false

while [ "$#" -gt 0 ]
do
    case "$1" in
        --port)
            if [ "$#" -lt 2 ] || [ -z "$2" ]
            then
                printf '%s\n' 'Missing serial port.' >&2
                exit 2
            fi
            serial_port=$2
            shift 2
            ;;
        --build-only) build_only=true; shift ;;
        --debug) kct_select_build_profile debug; shift ;;
        --balanced-release) kct_select_build_profile balanced_release; shift ;;
        --host-test) host_test=true; shift ;;
        --yes) confirm_flash=false; shift ;;
        --monitor) monitor=true; shift ;;
        --help|-h)
            printf '%s\n' 'Usage: build.zsh [--debug|--balanced-release] [--port PORT] [--build-only] [--yes] [--monitor] | build.zsh [--debug|--balanced-release] --host-test'
            exit 0
            ;;
        *) printf 'Unknown argument: %s\n' "$1" >&2; exit 2 ;;
    esac
done

build_directory=${KCT_HARDWARE_TEST_BUILD_DIR:-"${script_directory}/${firmware_build_directory_name}"}

# Native logic tests do not need ESP-IDF, a USB port or the device.
if [ "${host_test}" = true ]
then
    core_directory="${script_directory}/../../kct_esp_idf_core_components"
    if [ ! -f "${core_directory}/kct_lvgl_system/src/kct_lvgl_system_fps_meter.c" ]
    then
        printf '%s\n' 'Keep kct_esp_idf_core_components next to kct_esp_idf_test_applications.' >&2
        exit 1
    fi
    host_directory="${script_directory}/${host_build_directory_name}"
    mkdir -p -- "${host_directory}"
    "${CC:-cc}" -std=c17 "${host_optimization}" -g -Wall -Wextra -Werror -pedantic \
        -I"${script_directory}/main" \
        "${script_directory}/main/kct_guition_lvgl_terminal.c" \
        -I"${core_directory}/kct_lvgl_system/include" \
        "${core_directory}/kct_lvgl_system/src/kct_lvgl_system_fps_meter.c" \
        "${script_directory}/host_tests/kct_guition_lvgl_test.c" \
        -o "${host_directory}/kct_guition_lvgl_test"
    "${host_directory}/kct_guition_lvgl_test"
    exit 0
fi

if [ -z "${IDF_PATH:-}" ] || ! command -v idf.py >/dev/null 2>&1 || ! command -v python >/dev/null 2>&1
then
    printf '%s\n' 'Source your ESP-IDF export.sh before running this test.' >&2
    exit 1
fi

mkdir -p -- "${build_directory}"
build_directory=$(CDPATH= cd -- "${build_directory}" && pwd)

# The firmware configuration is isolated from the repository's normal build.
# Compile before connecting to the device so failed builds do not reset it.
idf.py -C "${script_directory}" -B "${build_directory}" \
    -D IDF_TARGET=esp32s3 -D "KCT_BUILD_PROFILE=${build_profile}" \
    -D "SDKCONFIG=${build_directory}/sdkconfig" build

if [ "${build_only}" = true ]
then
    exit 0
fi

# Only USB serial devices are auto-selected. Refuse ambiguous selections.
if [ -z "${serial_port}" ]
then
    serial_port=$(python - <<'PY'
import sys
from serial.tools import list_ports

ports = sorted({port.device for port in list_ports.comports()
                if port.vid is not None and port.pid is not None})
if len(ports) != 1:
    print("Expected exactly one USB serial device; found {}.".format(len(ports)),
          file=sys.stderr)
    for port in ports:
        print("  " + port, file=sys.stderr)
    print("Connect the Guition alone, or use --port PORT.", file=sys.stderr)
    sys.exit(1)
print(ports[0])
PY
    )
fi

printf 'Selected serial port: %s\n' "${serial_port}"
printf '%s\n' 'Only proceed if this is your Guition JC4827W543C (NV3041A / N4R8).'
printf '%s\n' 'Flashing overwrites the current firmware and may affect stored data.'

if [ "${confirm_flash}" = true ]
then
    printf '%s' 'Confirm the board and flash test firmware? [y/N] '
    if ! IFS= read -r response
    then
        exit 1
    fi
    case "${response}" in
        y|Y|yes|YES) ;;
        *) printf '%s\n' 'Flash cancelled.'; exit 1 ;;
    esac
fi

# ESP-IDF distributions use different major versions of esptool.
# Explicitly require an ESP32-S3; a successful probe does not prove board model.
esptool_command=$(python - <<'PY'
from importlib.metadata import version
print("flash-id" if int(version("esptool").split(".")[0]) >= 5 else "flash_id")
PY
)
python -m esptool --chip esp32s3 --port "${serial_port}" "${esptool_command}"

# Flash via the same verified port; do not let idf.py choose another device.
idf.py -C "${script_directory}" -B "${build_directory}" \
    -D IDF_TARGET=esp32s3 -D "KCT_BUILD_PROFILE=${build_profile}" \
    -D "SDKCONFIG=${build_directory}/sdkconfig" \
    -p "${serial_port}" flash

printf '%s\n' 'Flash complete. Inspect the GUI desktop, touch controls and FPS counter.'

if [ "${monitor}" = true ]
then
    idf.py -C "${script_directory}" -B "${build_directory}" \
        -D IDF_TARGET=esp32s3 -D "KCT_BUILD_PROFILE=${build_profile}" \
        -D "SDKCONFIG=${build_directory}/sdkconfig" \
        -p "${serial_port}" monitor
fi

# End of file.
