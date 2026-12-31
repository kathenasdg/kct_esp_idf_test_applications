#
# File: kct_guition_device_profile.cmake
#
# License: GPL-3.0-or-later
#

# Remove entries left by earlier builds before the core checks for obsolete selectors.
unset(KCT_DISPLAY_WITH_MCU_DEVICES_PROFILE CACHE)
unset(KCT_MCU_DEVELOPMENT_DEVICES_PROFILE CACHE)

# These hardware tests require the Guition pin map even when reusing a build directory.
set(KCT_DEVICE_PROFILE "guition_jc4827w543c" CACHE STRING "KCT device profile" FORCE)

# End of file.
