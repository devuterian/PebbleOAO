/* SPDX-FileCopyrightText: 2026 PebbleOS contributors */
/* SPDX-License-Identifier: Apache-2.0 */

#include "stubs_fonts.h"
#include "stubs_logging.h"

#include <pbl/kernel/time.h>
#include <pbl/kernel/work.h>
#include <pbl/wire/wire.h>

#include <pbl_test.h>
#include <pebble/core/pebble_tasks.h>
#include <pebble/process_management/pebble_process_md.h>
#include <pebble/services/clock.h>
#include <pebble/shell/prefs.h>
#include <pebble/shell/system_theme.h>

static DarkMode s_mode;
static DarkModeSchedule s_schedule;
static bool s_light;
static int s_hour, s_minute;
static PebbleTask s_task;
static ProcessAppSDKType s_sdk;
static uint64_t s_ticks;
static int s_dark_mode_events;

DarkMode shell_prefs_get_dark_mode(void) {
  return s_mode;
}
void shell_prefs_get_dark_mode_schedule(DarkModeSchedule *schedule) {
  *schedule = s_schedule;
}
PreferredContentSize system_theme_get_content_size(void) {
  return PreferredContentSizeDefault;
}
uint32_t light_get_ambient_gate_lux(void) {
  return s_light ? 100 : 0;
}
uint32_t backlight_get_ambient_threshold(void) {
  return 10;
}
uint64_t pbl_uptime_ticks(void) {
  return s_ticks;
}
static uint16_t s_sunrise_minute, s_sunset_minute;
uint16_t backlight_get_sunrise_minute(void) {
  return s_sunrise_minute;
}
uint16_t backlight_get_sunset_minute(void) {
  return s_sunset_minute;
}
void clock_get_time_tm(struct pbl_tm *value) {
  *value = (struct pbl_tm){.tm_hour = s_hour, .tm_min = s_minute};
}
PebbleTask pebble_task_get_current(void) {
  return s_task;
}
ProcessAppSDKType process_metadata_get_app_sdk_type(const PebbleProcessMd *md) {
  return s_sdk;
}
void pbl_wire_publish(struct pbl_wire_channel *chan, void *data) {
  if (chan == &dark_mode_chan) {
    s_dark_mode_events++;
  }
}

static struct pbl_work *s_pending;

bool pbl_work_submit(struct pbl_workq *q, struct pbl_work *work) {
  pbl_test_assert_ptr_eq(q, &pbl_sys_workq);
  if (s_pending) {
    pbl_test_assert_ptr_eq(work, s_pending);
    return false;
  }
  s_pending = work;
  return true;
}

static void prv_run_pending(void) {
  struct pbl_work *work = s_pending;
  pbl_test_assert(work);
  s_pending = nullptr;
  work->fn(work);
}

static void prv_check(void) {
  system_theme_request_dark_mode_check();
  prv_run_pending();
}

PBL_TEST_SETUP(system_dark_mode) {
  s_mode = DarkModeOff;
  s_light = true;
  s_task = PebbleTask_Main;
  s_sdk = ProcessAppSDKType_System;
  s_schedule = (DarkModeSchedule){.from_hour = 19, .to_hour = 7};
  s_hour = s_minute = 0;
  system_theme_set_dark_mode(false);
  // Expire the ambient light cache left by the previous test.
  s_ticks += 3600 * PBL_TICK_HZ;
}

PBL_TEST(system_dark_mode, manual_and_ambient) {
  prv_check();
  pbl_test_assert(!system_theme_is_dark_mode());
  s_mode = DarkModeOn;
  prv_check();
  pbl_test_assert(system_theme_is_dark_mode());
  pbl_test_assert_eq(system_theme_get_bg_color().argb, GColorBlack.argb);
  pbl_test_assert_eq(system_theme_get_fg_color().argb, GColorWhite.argb);
  s_mode = DarkModeAmbient;
  prv_check();
  pbl_test_assert(!system_theme_is_dark_mode());
  s_light = false;
  s_ticks += 30 * PBL_TICK_HZ;
  prv_check();
  pbl_test_assert(system_theme_is_dark_mode());
}

PBL_TEST(system_dark_mode, ambient_reading_is_cached) {
  s_mode = DarkModeAmbient;
  prv_check();
  pbl_test_assert(!system_theme_is_dark_mode());
  s_light = false;
  s_ticks += 30 * PBL_TICK_HZ - 1;
  prv_check();
  pbl_test_assert(!system_theme_is_dark_mode());
  s_ticks += 1;
  prv_check();
  pbl_test_assert(system_theme_is_dark_mode());
}

PBL_TEST(system_dark_mode, overnight_schedule_boundaries) {
  s_mode = DarkModeScheduled;
  s_hour = 18;
  s_minute = 59;
  prv_check();
  pbl_test_assert(!system_theme_is_dark_mode());
  s_hour = 19;
  s_minute = 0;
  prv_check();
  pbl_test_assert(system_theme_is_dark_mode());
  s_hour = 0;
  prv_check();
  pbl_test_assert(system_theme_is_dark_mode());
  s_hour = 7;
  prv_check();
  pbl_test_assert(!system_theme_is_dark_mode());
}

PBL_TEST(system_dark_mode, sunset_to_sunrise) {
  s_mode = DarkModeSunset;
  s_sunset_minute = 17 * 60 + 30;
  s_sunrise_minute = 7 * 60 + 15;
  s_hour = 17;
  s_minute = 29;
  prv_check();
  pbl_test_assert(!system_theme_is_dark_mode());
  s_minute = 30;
  prv_check();
  pbl_test_assert(system_theme_is_dark_mode());
  s_hour = 7;
  s_minute = 14;
  prv_check();
  pbl_test_assert(system_theme_is_dark_mode());
  s_minute = 15;
  prv_check();
  pbl_test_assert(!system_theme_is_dark_mode());
}

PBL_TEST(system_dark_mode, equal_schedule_is_off) {
  s_mode = DarkModeScheduled;
  s_schedule.to_hour = s_schedule.from_hour;
  s_hour = 19;
  prv_check();
  pbl_test_assert(!system_theme_is_dark_mode());
}

PBL_TEST(system_dark_mode, third_party_app_keeps_its_colors) {
  s_mode = DarkModeOn;
  s_task = PebbleTask_App;
  s_sdk = ProcessAppSDKType_Legacy3x;
  prv_check();
  pbl_test_assert(!system_theme_is_dark_mode());
  s_sdk = ProcessAppSDKType_System;
  prv_check();
  pbl_test_assert(system_theme_is_dark_mode());
}

PBL_TEST(system_dark_mode, check_announces_each_flip_once) {
  // Settle the state announced by earlier tests
  prv_check();
  s_dark_mode_events = 0;
  s_mode = DarkModeOn;
  prv_check();
  pbl_test_assert_eq(s_dark_mode_events, 1);
  prv_check();
  pbl_test_assert_eq(s_dark_mode_events, 1);
  s_mode = DarkModeOff;
  prv_check();
  pbl_test_assert_eq(s_dark_mode_events, 2);
}

PBL_TEST(system_dark_mode, ambient_flip_is_announced_from_the_sample) {
  s_mode = DarkModeAmbient;
  prv_check();
  s_dark_mode_events = 0;
  s_light = false;
  s_ticks += 30 * PBL_TICK_HZ;
  // Drawing uses the last sample; repeated reads enqueue only one refresh.
  pbl_test_assert(!system_theme_is_dark_mode());
  pbl_test_assert(!system_theme_is_dark_mode());
  pbl_test_assert_eq(s_dark_mode_events, 0);
  prv_run_pending();
  pbl_test_assert(system_theme_is_dark_mode());
  pbl_test_assert_eq(s_dark_mode_events, 1);
}
