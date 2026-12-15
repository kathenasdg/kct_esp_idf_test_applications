#!/bin/zsh
#
# File: build_all.zsh
#
# License: GPL-3.0-or-later
#

# Build every firmware project without probing, flashing or monitoring a board.
set -eu

script_directory=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)

if [ "$#" -ne 0 ]
then
    printf '%s\n' 'Usage: build_all.zsh (firmware builds only; no device required)' >&2
    exit 2
fi

if [ -z "${IDF_PATH:-}" ] || [ ! -f "${IDF_PATH}/tools/cmake/project.cmake" ] ||
    ! command -v idf.py >/dev/null 2>&1
then
    printf '%s\n' 'Source your ESP-IDF export.sh before running this test.' >&2
    exit 1
fi

# An optional separate build root permits clean regression builds without disturbing
# the normal per-application .build directories. Never share a CMake cache across apps.
build_root=${KCT_HARDWARE_TEST_BUILD_ROOT:-}
if [ -n "${build_root}" ]
then
    mkdir -p -- "${build_root}"
    build_root=$(CDPATH= cd -- "${build_root}" && pwd)
fi

passed=0
failed=0
for application_directory in "${script_directory}"/guition_*/
do
    application_directory=${application_directory%/}
    if [ ! -f "${application_directory}/CMakeLists.txt" ]
    then
        continue
    fi
    application_name=${application_directory##*/}
    if [ -n "${build_root}" ]
    then
        build_directory="${build_root}/${application_name}"
    else
        build_directory="${application_directory}/.build"
    fi
    mkdir -p -- "${build_directory}"
    printf '\n=== Building %s ===\n' "${application_name}"
    if idf.py -C "${application_directory}" -B "${build_directory}" \
        -D IDF_TARGET=esp32s3 -D "SDKCONFIG=${build_directory}/sdkconfig" build
    then
        passed=$((passed + 1))
    else
        printf 'FAIL: %s\n' "${application_name}" >&2
        failed=$((failed + 1))
    fi
done

printf '\nFirmware build summary: %s passed, %s failed.\n' "${passed}" "${failed}"
if [ "${failed}" -ne 0 ] || [ "${passed}" -eq 0 ]
then
    exit 1
fi

# End of file.
