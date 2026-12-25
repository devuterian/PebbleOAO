/* SPDX-FileCopyrightText: 2026 PebbleOS contributors */
/* SPDX-License-Identifier: Apache-2.0 */
#include <pbl_test.h>
#include <pebble/shell/charging_preferences.h>

PBL_TEST(charging_preferences, decimal_choices_and_full_charge) {
  char text[16];
  charging_display_format_percent(text, sizeof(text), 53253, 3);
  pbl_test_assert_str_eq(text, "53.253%");
  charging_display_format_percent(text, sizeof(text), 53253, 2);
  pbl_test_assert_str_eq(text, "53.25%");
  charging_display_format_percent(text, sizeof(text), 53253, 1);
  pbl_test_assert_str_eq(text, "53.2%");
  charging_display_format_percent(text, sizeof(text), 53253, 0);
  pbl_test_assert_str_eq(text, "53%");
  charging_display_format_percent(text, sizeof(text), 99999, 3);
  pbl_test_assert_str_eq(text, "99.999%");
  charging_display_format_percent(text, sizeof(text), 100000, 3);
  pbl_test_assert_str_eq(text, "100%");
  charging_display_format_percent(text, sizeof(text), 0, 3);
  pbl_test_assert_str_eq(text, "0.000%");
}
PBL_TEST(charging_preferences, invalid_stored_values_are_safe) {
  ChargingDisplayPrefs value = charging_display_normalize((ChargingDisplayPrefs){255,0,255,255});
  pbl_test_assert_eq(value.decimals, 3);
  pbl_test_assert_eq(value.seconds, 3);
  pbl_test_assert_eq(value.flags, ChargingDisplayStock);
  pbl_test_assert_eq(value.reserved, 0);
  value = charging_display_normalize((ChargingDisplayPrefs){0,60,0,0});
  pbl_test_assert_eq(value.flags, 31);
  pbl_test_assert_eq(value.seconds, 60);
}

PBL_TEST(charging_preferences, three_display_modes) {
  const uint8_t modes[] = {31, ChargingDisplayStock,
                          ChargingDisplayIcon | ChargingDisplayPercent};
  for (unsigned i = 0; i < sizeof(modes); i++) {
    ChargingDisplayPrefs prefs = CHARGING_DISPLAY_DEFAULTS;
    prefs.flags = modes[i];
    pbl_test_assert_eq(charging_display_normalize(prefs).flags, modes[i]);
  }
}
