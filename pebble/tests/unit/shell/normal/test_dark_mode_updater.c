/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#include <pbl/cron/cron.h>

#include <apps/normal/shell/normal/dark_mode_updater.h>
#include <pbl_test.h>
#include <pebble/shell/prefs.h>
#include <pebble/shell/system_theme.h>

static DarkMode s_mode;
static DarkModeSchedule s_schedule;

DarkMode shell_prefs_get_dark_mode(void) {
  return s_mode;
}

void shell_prefs_get_dark_mode_schedule(DarkModeSchedule *schedule_out) {
  *schedule_out = s_schedule;
}

static int s_checks;
static struct pbl_cron_job *s_jobs[2];

void system_theme_request_dark_mode_check(void) {
  s_checks++;
}

time_t pbl_cron_job_schedule(struct pbl_cron_job *job) {
  for (size_t i = 0; i < 2; i++) {
    if (!s_jobs[i]) {
      s_jobs[i] = job;
      return 1;
    }
  }
  pbl_test_assert(false);
  return 0;
}

bool pbl_cron_job_unschedule(struct pbl_cron_job *job) {
  for (size_t i = 0; i < 2; i++) {
    if (s_jobs[i] == job) {
      s_jobs[i] = nullptr;
      return true;
    }
  }
  return false;
}

static bool prv_is_active(int from_hour, int from_minute, int to_hour, int to_minute, int hour,
                          int minute) {
  const DarkModeSchedule schedule = {
    .from_hour = from_hour,
    .from_minute = from_minute,
    .to_hour = to_hour,
    .to_minute = to_minute,
  };
  return dark_mode_schedule_is_active(&schedule, hour * 60 + minute);
}

// Setup
////////////////////////////////////////////////////////////////

PBL_TEST_SETUP(dark_mode_updater) {
  s_jobs[0] = s_jobs[1] = nullptr;
  s_mode = DarkModeOff;
  s_schedule = (DarkModeSchedule){.from_hour = 19, .from_minute = 0, .to_hour = 7};
  s_checks = 0;
}

// Tests
////////////////////////////////////////////////////////////////

PBL_TEST(dark_mode_updater, schedule_within_day) {
  pbl_test_assert(!prv_is_active(9, 30, 17, 0, 9, 29));
  pbl_test_assert(prv_is_active(9, 30, 17, 0, 9, 30));
  pbl_test_assert(prv_is_active(9, 30, 17, 0, 16, 59));
  pbl_test_assert(!prv_is_active(9, 30, 17, 0, 17, 0));
  pbl_test_assert(!prv_is_active(9, 30, 17, 0, 23, 59));
}

PBL_TEST(dark_mode_updater, schedule_wraps_past_midnight) {
  pbl_test_assert(!prv_is_active(19, 0, 7, 0, 18, 59));
  pbl_test_assert(prv_is_active(19, 0, 7, 0, 19, 0));
  pbl_test_assert(prv_is_active(19, 0, 7, 0, 23, 59));
  pbl_test_assert(prv_is_active(19, 0, 7, 0, 0, 0));
  pbl_test_assert(prv_is_active(19, 0, 7, 0, 6, 59));
  pbl_test_assert(!prv_is_active(19, 0, 7, 0, 7, 0));
  pbl_test_assert(!prv_is_active(19, 0, 7, 0, 12, 0));
}

PBL_TEST(dark_mode_updater, schedule_ends_at_midnight) {
  pbl_test_assert(prv_is_active(22, 0, 0, 0, 23, 59));
  pbl_test_assert(!prv_is_active(22, 0, 0, 0, 0, 0));
  pbl_test_assert(prv_is_active(0, 0, 6, 0, 0, 0));
  pbl_test_assert(!prv_is_active(0, 0, 6, 0, 23, 59));
}

PBL_TEST(dark_mode_updater, schedule_start_equals_end_is_empty) {
  for (int minute = 0; minute < 24 * 60; minute++) {
    pbl_test_assert(!prv_is_active(8, 15, 8, 15, minute / 60, minute % 60));
  }
}

PBL_TEST(dark_mode_updater, manual_mode_checks_only_on_changes_and_init) {
  dark_mode_updater_init();
  pbl_test_assert_eq(s_checks, 1);
  s_mode = DarkModeOn;
  dark_mode_updater_prefs_changed();
  dark_mode_updater_handle_clock_change();
  dark_mode_updater_handle_backlight_on();
  pbl_test_assert_eq(s_checks, 2);
  pbl_test_assert(!s_jobs[0] && !s_jobs[1]);
  s_mode = DarkModeOff;
  dark_mode_updater_prefs_changed();
  pbl_test_assert_eq(s_checks, 3);
}

PBL_TEST(dark_mode_updater, ambient_checks_on_backlight) {
  s_mode = DarkModeAmbient;
  dark_mode_updater_init();
  dark_mode_updater_handle_backlight_on();
  pbl_test_assert_eq(s_checks, 2);
  pbl_test_assert(!s_jobs[0] && !s_jobs[1]);
}

PBL_TEST(dark_mode_updater, schedule_follows_edges_and_clock_changes) {
  s_mode = DarkModeScheduled;
  dark_mode_updater_init();
  pbl_test_assert(s_jobs[0] && s_jobs[1]);
  pbl_test_assert_eq(s_jobs[0]->hour, 19);
  pbl_test_assert_eq(s_jobs[1]->hour, 7);
  for (int i = 0; i < 2; ++i) {
    struct pbl_cron_job *job = s_jobs[i];
    s_jobs[i] = nullptr;
    job->cb(job, job->cb_data);
    pbl_test_assert_ptr_eq(s_jobs[i], job);
    pbl_test_assert_eq(s_checks, 2 + i);
  }
  dark_mode_updater_handle_clock_change();
  pbl_test_assert_eq(s_checks, 4);
  s_mode = DarkModeOff;
  dark_mode_updater_prefs_changed();
  pbl_test_assert(!s_jobs[0] && !s_jobs[1]);
  pbl_test_assert_eq(s_checks, 5);
}

PBL_TEST(dark_mode_updater, schedule_change_applies_right_away) {
  s_mode = DarkModeScheduled;
  dark_mode_updater_init();
  s_schedule = (DarkModeSchedule){.from_hour = 11, .from_minute = 30, .to_hour = 13};
  dark_mode_updater_prefs_changed();
  pbl_test_assert_eq(s_checks, 2);
  pbl_test_assert(s_jobs[0] && s_jobs[1]);
  pbl_test_assert_eq(s_jobs[0]->hour, 11);
  pbl_test_assert_eq(s_jobs[0]->minute, 30);
  pbl_test_assert_eq(s_jobs[1]->hour, 13);
}
