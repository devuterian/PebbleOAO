/* SPDX-License-Identifier: Apache-2.0 */
#include <pbl_test.h>
#include "pebble/services/hourly_chime.h"
#include "pebble/services/notifications/work_mode.h"
#include "pbl/settings/settings.h"

#include <errno.h>
#include "pebble/services/speaker/speaker_service.h"
#include <pbl/kernel/work.h>
#include "pebble/services/time.h"
#include <string.h>
#include <stdlib.h>

static time_t s_now;
static int s_timezone_hours;
struct pbl_tm *pbl_localtime_r(const time_t *epoch, struct pbl_tm *result) {
  const time_t local = *epoch + s_timezone_hours * 3600;
  *result = (struct pbl_tm){
      .tm_hour = (local / 3600) % 24, .tm_min = (local / 60) % 60, .tm_sec = local % 60};
  return result;
}
static bool s_dnd, s_muted, s_low_power, s_updating, s_has_saved, s_write_fails;
static uint8_t s_volume;
static WorkModeAlertStyle s_work_mode_style;
static SpeakerState s_speaker_state;
static HourlyChimeSettings s_saved;
static pbl_work_call_fn_t s_pending;
static void *s_context;
static unsigned s_plays, s_queued, s_writes;

time_t pbl_realtime(void) {
  return s_now;
}
bool do_not_disturb_is_active(void) {
  return s_dnd;
}
bool low_power_is_active(void) {
  return s_low_power;
}
bool firmware_update_is_in_progress(void) {
  return s_updating;
}
bool speaker_service_is_muted(void) {
  return s_muted;
}
uint8_t alerts_preferences_get_speaker_volume(void) {
  return s_volume;
}
WorkModeAlertStyle work_mode_get_alert_style(AlertType type) {
  return s_work_mode_style;
}
SpeakerState speaker_service_get_state(void) {
  return s_speaker_state;
}
bool speaker_service_play_chime_resource(uint32_t id) {
  s_plays++;
  return true;
}
bool pbl_sys_work_try_call(pbl_work_call_fn_t cb, void *data) {
  pbl_test_assert(!s_pending);
  s_pending = cb;
  s_context = data;
  s_queued++;
  return true;
}
int pbl_settings_open(struct pbl_settings_file *file, const char *name, int max_used_space) {
  return name[0] == '/' ? 0 : -ENOENT;
}
void pbl_settings_close(struct pbl_settings_file *file) {}
int pbl_settings_get(struct pbl_settings_file *file, const void *key, size_t key_len,
                     void *val_out, size_t val_out_len) {
  if (!s_has_saved) {
    return -ENOENT;
  }
  memcpy(val_out, &s_saved, val_out_len);
  return 0;
}
int pbl_settings_set(struct pbl_settings_file *file, const void *key, size_t key_len,
                     const void *val, size_t val_len) {
  if (s_write_fails) {
    return -EIO;
  }
  memcpy(&s_saved, val, val_len);
  s_has_saved = true;
  s_writes++;
  return 0;
}
static void prv_drain(void) {
  if (s_pending) {
    pbl_work_call_fn_t cb = s_pending;
    s_pending = NULL;
    cb(s_context);
  }
}
static void prv_tick(int hour, int minute, int second) {
  s_now = 1704067200 + hour * 3600 + minute * 60 + second;  // 2024-01-01 UTC
  hourly_chime_tick(s_now);
  prv_drain();
}
PBL_TEST_SETUP(hourly_chime) {
  s_timezone_hours = 0;
  s_dnd = s_muted = s_low_power = s_updating = s_has_saved = s_write_fails = false;
  s_volume = 100;
  s_work_mode_style = WorkModeAlertStyle_Vibrate;
  s_speaker_state = SpeakerStateIdle;
  s_pending = NULL;
  s_plays = s_queued = s_writes = 0;
  hourly_chime_init();
  HourlyChimeSettings settings = hourly_chime_get_settings();
  settings.enabled = 1;
  pbl_test_assert(hourly_chime_set_settings(&settings));
  s_writes = 0;
}
PBL_TEST(hourly_chime, off_until_enabled) {
  s_has_saved = false;
  hourly_chime_init();
  pbl_test_assert_eq(hourly_chime_get_settings().enabled, 0);
  prv_tick(10, 0, 0);
  pbl_test_assert_eq(s_plays, 0);
}
PBL_TEST(hourly_chime, default_boundaries_and_no_polling_or_writes) {
  for (int minute = 0; minute < 1440; minute++) {
    prv_tick(minute / 60, minute % 60, 0);
  }
  pbl_test_assert_eq(s_plays, 14);  // 10:00 through 23:00, midnight excluded.
  pbl_test_assert_eq(s_queued, 14);
  pbl_test_assert_eq(s_writes, 0);
}
PBL_TEST(hourly_chime, half_hour_and_overnight) {
  HourlyChimeSettings settings = {
      .start_minute = 22 * 60, .end_minute = 2 * 60, .interval_minutes = 30, .enabled = 1};
  pbl_test_assert(hourly_chime_set_settings(&settings));
  for (int minute = 0; minute < 1440; minute++) {
    prv_tick(minute / 60, minute % 60, 0);
  }
  pbl_test_assert_eq(s_plays, 8);
  pbl_test_assert_eq(s_writes, 1);
}
PBL_TEST(hourly_chime, dnd_mute_zero_volume_low_power_update_and_busy) {
  s_dnd = true;
  prv_tick(10, 0, 0);
  s_dnd = false;
  s_muted = true;
  prv_tick(11, 0, 0);
  s_muted = false;
  s_volume = 0;
  prv_tick(12, 0, 0);
  s_volume = 100;
  s_low_power = true;
  prv_tick(13, 0, 0);
  s_low_power = false;
  s_updating = true;
  prv_tick(14, 0, 0);
  s_updating = false;
  s_speaker_state = SpeakerStatePlaying;
  prv_tick(15, 0, 0);
  pbl_test_assert_eq(s_plays, 0);
}
PBL_TEST(hourly_chime, late_and_duplicate_callbacks) {
  prv_tick(10, 0, 0);
  prv_tick(10, 0, 1);
  prv_tick(10, 0, 4);
  prv_tick(11, 0, 5);
  prv_tick(12, 0, 59);
  pbl_test_assert_eq(s_plays, 1);
  pbl_test_assert_eq(s_queued, 1);
}
PBL_TEST(hourly_chime, rechecks_dnd_disabled_and_clock_change_after_queue) {
  s_now = 1704103200;
  hourly_chime_tick(s_now);
  s_dnd = true;
  prv_drain();
  s_dnd = false;
  s_now += 3600;
  hourly_chime_tick(s_now);
  s_now += 60;
  prv_drain();
  s_now += 3540;
  hourly_chime_tick(s_now);
  HourlyChimeSettings settings = hourly_chime_get_settings();
  settings.enabled = 0;
  pbl_test_assert(hourly_chime_set_settings(&settings));
  prv_drain();
  pbl_test_assert_eq(s_plays, 0);
  prv_tick(13, 0, 0);
  pbl_test_assert_eq(s_queued, 3);
}
PBL_TEST(hourly_chime, persistence_validation_and_write_failure) {
  HourlyChimeSettings settings = hourly_chime_get_settings();
  settings.interval_minutes = 30;
  pbl_test_assert(hourly_chime_set_settings(&settings));
  hourly_chime_init();
  pbl_test_assert_eq(hourly_chime_get_settings().interval_minutes, 30);
  s_write_fails = true;
  settings.enabled = 0;
  pbl_test_assert(!hourly_chime_set_settings(&settings));
  pbl_test_assert_eq(hourly_chime_get_settings().enabled, 1);
  s_write_fails = false;
  settings.start_minute = 1440;
  pbl_test_assert(!hourly_chime_set_settings(&settings));
  s_saved.interval_minutes = 0;
  hourly_chime_init();
  pbl_test_assert_eq(hourly_chime_get_settings().interval_minutes, 60);
}
PBL_TEST(hourly_chime, local_timezone_and_equal_endpoints) {
  s_timezone_hours = 9;
  HourlyChimeSettings settings = hourly_chime_get_settings();
  prv_tick(1, 0, 0);  // 10:00 in Korea.
  pbl_test_assert_eq(s_plays, 1);
  settings.start_minute = settings.end_minute = 0;
  pbl_test_assert(hourly_chime_set_settings(&settings));
  prv_tick(15, 0, 0);  // Midnight in Korea, all-day schedule.
  pbl_test_assert_eq(s_plays, 2);
}

PBL_TEST(hourly_chime, work_mode_follows_notification_style) {
  s_work_mode_style = WorkModeAlertStyle_Silent;
  prv_tick(10, 0, 0);
  s_work_mode_style = WorkModeAlertStyle_Flash;
  prv_tick(11, 0, 0);
  pbl_test_assert_eq(s_plays, 0);
  s_work_mode_style = WorkModeAlertStyle_Vibrate;
  prv_tick(12, 0, 0);
  pbl_test_assert_eq(s_plays, 1);
}
