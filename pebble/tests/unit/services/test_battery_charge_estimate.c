/* SPDX-FileCopyrightText: 2026 PebbleOS contributors */
/* SPDX-License-Identifier: Apache-2.0 */
#include <pbl_test.h>
#include "services/battery/charge_estimate.h"

PBL_TEST(battery_charge_estimate, uses_full_charge_model_for_100) {
  pbl_test_assert_eq(charge_estimate_seconds(100, 3600, 5000, 6000, 600), 3600);
  pbl_test_assert_eq(charge_estimate_seconds(100, 86400, 5000, 6000, 600), 0);
}
PBL_TEST(battery_charge_estimate, uses_observed_rate_below_full) {
  // Ten percent in ten minutes: another twenty percent takes twenty minutes.
  pbl_test_assert_eq(charge_estimate_seconds(80, 9999, 5000, 6000, 600), 1200);
  pbl_test_assert_eq(charge_estimate_seconds(80, 9999, 7700, 7800, 180), 360);
  pbl_test_assert_eq(charge_estimate_seconds(90, 9999, 5000, 6000, 600), 1800);
}
PBL_TEST(battery_charge_estimate, rejects_insufficient_or_invalid_samples) {
  pbl_test_assert_eq(charge_estimate_seconds(80, 0, 5000, 6000, 179), 0);
  pbl_test_assert_eq(charge_estimate_seconds(80, 0, 5000, 5099, 600), 0);
  pbl_test_assert_eq(charge_estimate_seconds(80, 0, 5000, 4900, 600), 0);
  pbl_test_assert_eq(charge_estimate_seconds(80, 0, 5000, 5000, 600), 0);
  pbl_test_assert_eq(charge_estimate_seconds(80, 0, 7800, 8000, 600), 0);
  pbl_test_assert_eq(charge_estimate_seconds(80, 0, 100, 200, 86400), 0);
}
