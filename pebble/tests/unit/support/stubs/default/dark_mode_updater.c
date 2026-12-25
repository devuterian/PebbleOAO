/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#include <pbl/kernel/compiler.h>

#include <apps/normal/shell/normal/dark_mode_updater.h>

bool PBL_WEAK dark_mode_schedule_is_active(const DarkModeSchedule *schedule, int minute_of_day) {
  return false;
}

void PBL_WEAK dark_mode_updater_init(void) {
}

void PBL_WEAK dark_mode_updater_prefs_changed(void) {
}

void PBL_WEAK dark_mode_updater_handle_clock_change(void) {
}

void PBL_WEAK dark_mode_updater_handle_backlight_on(void) {
}
