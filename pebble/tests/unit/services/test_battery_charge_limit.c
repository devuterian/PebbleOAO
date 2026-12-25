/* SPDX-FileCopyrightText: 2026 PebbleOS contributors */
/* SPDX-License-Identifier: Apache-2.0 */

#include "pebble/services/battery/battery_charge_limit.h"
#include "stubs_logging.h"

#include <errno.h>

#include <pbl/kernel/work.h>

#include <pbl_test.h>
#include <pebble/core/event_loop.h>

static uint8_t s_limit;
static bool s_charging;
static bool s_fail_next;
static uint32_t s_millipercent;
uint32_t battery_state_get_millipercent(void) {
  return s_millipercent;
}
static int s_writes, s_callbacks;
static BatteryChargeState s_charge;
static struct pbl_wallclock_work *s_timer;
struct pbl_workq pbl_sys_workq_high;
static pbl_work_call_fn_t s_callback;

bool shell_prefs_get_charge_limit_enabled(void) {
  return s_limit < 100;
}
uint8_t shell_prefs_get_charge_limit_percent(void) {
  return s_limit;
}
const struct pbl_charger *const CHARGER = NULL;
int pbl_charger_enable(const struct pbl_charger *charger, bool enable) {
  s_writes++;
  if (s_fail_next) {
    s_fail_next = false;
    return -EIO;
  }
  s_charging = enable;
  return 0;
}
BatteryChargeState battery_get_charge_state(void) {
  return s_charge;
}
void pbl_wallclock_work_init(struct pbl_wallclock_work *w, pbl_work_fn_t fn) {
  *w = (struct pbl_wallclock_work){};
  w->work.fn = fn;
}
void pbl_wallclock_work_start(struct pbl_workq *q, struct pbl_wallclock_work *w, uint32_t unit_s,
                              uint32_t every) {
  pbl_test_assert_eq(unit_s * every, 60);
  s_timer = w;
}
bool pbl_wallclock_work_is_running(const struct pbl_wallclock_work *w) {
  return s_timer == w;
}
bool pbl_wallclock_work_stop(struct pbl_wallclock_work *w) {
  if (s_timer != w) {
    return false;
  }
  s_timer = NULL;
  return true;
}
void main_work_call(pbl_work_call_fn_t callback, void *data) {
  s_callbacks++;
  s_callback = callback;
}

static void prv_evaluate(int pct, bool plugged) {
  s_millipercent = pct * 1000U;
  battery_charge_limit_evaluate((PreciseBatteryChargeState){.pct = pct, .is_plugged = plugged});
}

PBL_TEST_SETUP(battery_charge_limit) {
  s_limit = 100;
  prv_evaluate(0, false);
  s_limit = 80;
  s_charging = true;
  s_writes = s_callbacks = 0;
  s_timer = NULL;
  s_charge = (BatteryChargeState){.charge_percent = 50, .is_plugged = true};
  battery_charge_limit_init();
  pbl_test_assert_eq(s_callbacks, 1);
  s_callback(NULL);
  s_callbacks = 0;
}

PBL_TEST(battery_charge_limit, stops_at_80_and_resumes_at_77) {
  prv_evaluate(79, true);
  pbl_test_assert_eq(s_writes, 0);
  prv_evaluate(80, true);
  pbl_test_assert(!s_charging);
  pbl_test_assert(battery_charge_limit_is_active());
  prv_evaluate(79, true);
  prv_evaluate(78, true);
  pbl_test_assert(!s_charging);
  prv_evaluate(77, true);
  pbl_test_assert(s_charging);
  pbl_test_assert(!battery_charge_limit_is_active());
}

PBL_TEST(battery_charge_limit, unplug_restores_charger_for_next_connection) {
  prv_evaluate(85, true);
  prv_evaluate(85, false);
  pbl_test_assert(s_charging);
  pbl_test_assert(!battery_charge_limit_is_active());
  prv_evaluate(70, true);
  pbl_test_assert(s_charging);
}

PBL_TEST(battery_charge_limit, timer_only_runs_while_enabled_and_plugged) {
  pbl_test_assert(s_timer);
  prv_evaluate(50, false);
  pbl_test_assert(!s_timer);
  prv_evaluate(50, true);
  pbl_test_assert(s_timer);
  s_limit = 100;
  prv_evaluate(50, true);
  pbl_test_assert(!s_timer);
}

PBL_TEST(battery_charge_limit, disabling_restores_charging) {
  prv_evaluate(80, true);
  s_limit = 100;
  prv_evaluate(80, true);
  pbl_test_assert(s_charging);
  pbl_test_assert(!battery_charge_limit_is_active());
}

PBL_TEST(battery_charge_limit, timer_defers_hardware_write_to_kernel) {
  s_millipercent = 80000;
  s_charge = (BatteryChargeState){.charge_percent = 80, .is_plugged = true};
  s_timer->work.fn(&s_timer->work);
  pbl_test_assert_eq(s_callbacks, 1);
  pbl_test_assert_eq(s_writes, 0);
  s_callback(NULL);
  pbl_test_assert(!s_charging);
}

PBL_TEST(battery_charge_limit, does_not_round_thresholds_up) {
  s_millipercent = 79999;
  battery_charge_limit_evaluate((PreciseBatteryChargeState){.pct = 80, .is_plugged = true});
  pbl_test_assert(!battery_charge_limit_is_active());
  prv_evaluate(80, true);
  s_millipercent = 77001;
  battery_charge_limit_evaluate((PreciseBatteryChargeState){.pct = 78, .is_plugged = true});
  pbl_test_assert(battery_charge_limit_is_active());
  prv_evaluate(77, true);
  pbl_test_assert(!battery_charge_limit_is_active());
}

PBL_TEST(battery_charge_limit, supports_90_percent_mode) {
  s_limit = 90;
  prv_evaluate(89, true);
  pbl_test_assert(!battery_charge_limit_is_active());
  prv_evaluate(90, true);
  pbl_test_assert(battery_charge_limit_is_active());
  prv_evaluate(87, true);
  pbl_test_assert(!battery_charge_limit_is_active());
}

PBL_TEST(battery_charge_limit, one_time_full_resets_after_unplug) {
  prv_evaluate(80, true);
  pbl_test_assert(battery_charge_limit_is_active());
  battery_charge_limit_charge_once_to_full();
  s_callback(NULL);
  pbl_test_assert(s_charging);
  pbl_test_assert(battery_charge_limit_is_once_to_full());
  prv_evaluate(90, false);
  pbl_test_assert(!battery_charge_limit_is_once_to_full());
}

PBL_TEST(battery_charge_limit, reasserts_limit_when_charger_is_reenabled) {
  prv_evaluate(85, true);
  pbl_test_assert(battery_charge_limit_is_active());
  // e.g. the fuel gauge enabling the charger after its first update at boot
  s_charging = true;
  prv_evaluate(85, true);
  pbl_test_assert(!s_charging);
  pbl_test_assert(battery_charge_limit_is_active());
}

static void prv_tick(void) {
  pbl_test_assert(s_timer);
  s_timer->work.fn(&s_timer->work);
  s_callback(NULL);
}

PBL_TEST(battery_charge_limit, retry_stop_and_resume) {
  s_fail_next = true;
  prv_evaluate(80, true);
  pbl_test_assert(!battery_charge_limit_is_active());
  pbl_test_assert(s_charging);
  prv_tick();
  pbl_test_assert(battery_charge_limit_is_active());
  pbl_test_assert(!s_charging);
  s_fail_next = true;
  prv_evaluate(77, true);
  pbl_test_assert(battery_charge_limit_is_active());
  pbl_test_assert(!s_charging);
  prv_tick();
  pbl_test_assert(!battery_charge_limit_is_active());
  pbl_test_assert(s_charging);
}

PBL_TEST(battery_charge_limit, retry_disable) {
  prv_evaluate(80, true);
  s_limit = 100;
  s_fail_next = true;
  prv_evaluate(80, true);
  pbl_test_assert(battery_charge_limit_is_active());
  prv_tick();
  pbl_test_assert(s_charging);
  pbl_test_assert(!battery_charge_limit_is_active());
  pbl_test_assert(!s_timer);
}

PBL_TEST(battery_charge_limit, retry_one_time_full) {
  prv_evaluate(80, true);
  s_fail_next = true;
  battery_charge_limit_charge_once_to_full();
  pbl_test_assert(battery_charge_limit_is_active());
  pbl_test_assert(!battery_charge_limit_is_once_to_full());
  prv_tick();
  pbl_test_assert(s_charging);
  pbl_test_assert(battery_charge_limit_is_once_to_full());
  pbl_test_assert(!s_timer);
  prv_evaluate(80, false);
}
