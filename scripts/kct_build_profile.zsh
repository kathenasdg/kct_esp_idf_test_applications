#
# File: kct_build_profile.zsh
#
# License: GPL-3.0-or-later
#

# Shared by the individual application scripts and the firmware build runner.
# Keep these values in sync with cmake/kct_application_build_configuration.cmake.
kct_select_build_profile()
{
    case "$1" in
        debug)
            build_profile=debug
            host_optimization=-Og
            profile_suffix=""
            ;;
        balanced_release)
            build_profile=balanced_release
            host_optimization=-O2
            profile_suffix=-release
            ;;
        *)
            printf 'Unknown build profile: %s\n' "$1" >&2
            return 2
            ;;
    esac

    firmware_build_directory_name="build${profile_suffix}"
    host_build_directory_name="host-build${profile_suffix}"
}

# End of file.
