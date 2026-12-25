/* SPDX-License-Identifier: Apache-2.0 */
#include <pbl_test.h>
#include "pebble/services/speaker/key_sounds.h"
#include "pbl/settings/settings.h"

#include "fake_settings.h"
#include <pbl/kernel/work.h>

static unsigned s_plays, s_stops;
static uint8_t s_last_volume;

void speaker_service_play_ui_pcm(const int16_t *samples, uint32_t count, uint8_t volume,
                                 bool absolute) {
  s_plays++;
  s_last_volume = volume;
}
bool speaker_service_preview_chime_resource(uint32_t id, uint8_t volume) {
  return true;
}
void speaker_service_stop_ui(void) {
  s_stops++;
}
bool do_not_disturb_is_active(void) {
  return false;
}
bool low_power_is_active(void) {
  return false;
}
bool firmware_update_is_in_progress(void) {
  return false;
}
size_t pbl_sys_work_num_free(void) {
  return 8;
}
bool pbl_sys_work_call(pbl_work_call_fn_t cb, void *data) {
  cb(data);
  return true;
}

static KeySoundSettings prv_settings(uint8_t enabled, uint8_t status_enabled) {
  return (KeySoundSettings){
      .enabled = enabled, .level = 3, .status_enabled = status_enabled, .chime_level = 5};
}

PBL_TEST_SETUP(key_sounds) {
  fake_settings_reset();
  s_plays = s_stops = 0;
  s_last_volume = 0;
  key_sounds_init();
}

PBL_TEST(key_sounds, defaults_are_off) {
  const KeySoundSettings settings = key_sounds_get_settings();
  pbl_test_assert_eq(settings.enabled, 0);
  pbl_test_assert_eq(settings.status_enabled, 0);
  pbl_test_assert_eq(settings.level, 3);
  pbl_test_assert_eq(settings.chime_level, 5);
}

PBL_TEST(key_sounds, toggles_are_saved_and_read_at_boot) {
  pbl_test_assert(key_sounds_set_settings(prv_settings(1, 1)));
  pbl_test_assert_eq(key_sounds_get_settings().enabled, 1);
  pbl_test_assert_eq(key_sounds_get_settings().status_enabled, 1);

  KeySoundSettings volumes = prv_settings(1, 1);
  volumes.level = 5;
  volumes.chime_level = 2;
  pbl_test_assert(key_sounds_set_settings(volumes));

  key_sounds_init();
  const KeySoundSettings saved = key_sounds_get_settings();
  pbl_test_assert_eq(saved.enabled, 1);
  pbl_test_assert_eq(saved.status_enabled, 1);
  pbl_test_assert_eq(saved.level, 5);
  pbl_test_assert_eq(saved.chime_level, 2);
}

PBL_TEST(key_sounds, turning_off_stops_and_is_saved) {
  pbl_test_assert(key_sounds_set_settings(prv_settings(1, 0)));
  pbl_test_assert(key_sounds_set_settings(prv_settings(0, 0)));
  pbl_test_assert_eq(s_stops, 1);
  key_sounds_init();
  pbl_test_assert_eq(key_sounds_get_settings().enabled, 0);
}

PBL_TEST(key_sounds, invalid_values_are_rejected) {
  KeySoundSettings settings = prv_settings(2, 0);
  pbl_test_assert(!key_sounds_set_settings(settings));
  settings = prv_settings(1, 0);
  settings.level = 6;
  pbl_test_assert(!key_sounds_set_settings(settings));
  settings.level = 3;
  settings.chime_level = 0;
  pbl_test_assert(!key_sounds_set_settings(settings));
  pbl_test_assert_eq(key_sounds_get_settings().enabled, 0);
}

PBL_TEST(key_sounds, status_sounds_follow_their_own_toggle) {
  key_sounds_play(KeySoundBatteryLow);
  pbl_test_assert_eq(s_plays, 0);

  pbl_test_assert(key_sounds_set_settings(prv_settings(1, 0)));
  key_sounds_play(KeySoundSelect);
  pbl_test_assert_eq(s_plays, 1);
  pbl_test_assert_eq(s_last_volume, key_sounds_volume(3));
  key_sounds_play(KeySoundBatteryLow);
  pbl_test_assert_eq(s_plays, 1);

  pbl_test_assert(key_sounds_set_settings(prv_settings(1, 1)));
  key_sounds_play(KeySoundBatteryLow);
  pbl_test_assert_eq(s_plays, 2);
}
