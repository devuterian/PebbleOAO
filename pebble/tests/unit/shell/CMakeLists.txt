# SPDX-FileCopyrightText: 2026 Core Devices LLC
# SPDX-License-Identifier: Apache-2.0

pebble_unit_test(test_system_theme
  SOURCES
    pebble/apps/common/shell/system_theme.c
    pebble/apps/common/shell/system_theme_style.c
  FUZZ
)

pebble_unit_test(test_system_dark_mode
  SOURCES
    pebble/apps/common/shell/system_theme.c
    pebble/apps/common/shell/system_theme_style.c
    pebble/apps/normal/shell/normal/dark_mode_updater.c
  PLATFORMS emery
  DEFINES CONFIG_BACKLIGHT_HAS_COLOR=1
)

pebble_unit_test(test_charging_preferences)

add_subdirectory(normal)
