/* SPDX-FileCopyrightText: 2026 Shashvat Prabhu */
/* SPDX-License-Identifier: Apache-2.0 */

#include "pebble/services/battery/battery_charge_limit.h"

#include <pbl/drivers/power/battery.h>
#include <pbl/drivers/power/charger.h>
#include <pbl/kernel/work.h>
#include <pbl/logging/logging.h>

#include <pebble/core/event_loop.h>
#include <pebble/shell/prefs.h>

#define CHARGE_RESUME_HYSTERESIS_PCT 3U
#define PERIODIC_CHECK_INTERVAL_S    60U

typedef enum {
  ChargeLimitState_Idle,
  ChargeLimitState_Holding,
  ChargeLimitState_OnceWaitPlug,
  ChargeLimitState_OncePlugged,
} ChargeLimitState;

static ChargeLimitState s_state = ChargeLimitState_Idle;
static bool s_once_pending;
static struct pbl_wallclock_work s_periodic_timer;
static volatile uint32_t s_stop_mpct = 80000U;

static void prv_set_timer(bool run) {
  const bool running = pbl_wallclock_work_is_running(&s_periodic_timer);
  if (run && !running) {
    pbl_wallclock_work_start(&pbl_sys_workq_high, &s_periodic_timer, PERIODIC_CHECK_INTERVAL_S, 1);
  } else if (!run && running) {
    pbl_wallclock_work_stop(&s_periodic_timer);
  }
}

static bool prv_release_hold(void) {
  if (s_state == ChargeLimitState_Holding) {
    if (pbl_charger_enable(CHARGER, true) != 0) {
      prv_set_timer(true);
      return false;
    }
    s_state = ChargeLimitState_Idle;
  }
  return true;
}

static void prv_evaluate_current(void *unused) {
  const BatteryChargeState c = battery_get_charge_state();
  battery_charge_limit_evaluate((PreciseBatteryChargeState){
    .pct = c.charge_percent,
    .is_plugged = c.is_plugged,
    .is_charging = c.is_charging
  });
}

static void prv_periodic_timer_cb(struct pbl_work *work) {
  battery_charge_limit_refresh();
}

void battery_charge_limit_refresh(void) {
  main_work_call(prv_evaluate_current, NULL);
}

void battery_charge_limit_init(void) {
  pbl_wallclock_work_init(&s_periodic_timer, prv_periodic_timer_cb);
  battery_charge_limit_refresh();
}

uint32_t battery_charge_limit_get_stop_mpct(void) {
  return s_stop_mpct;
}

uint32_t battery_charge_limit_get_resume_mpct(void) {
  return s_stop_mpct - CHARGE_RESUME_HYSTERESIS_PCT * 1000U;
}

void battery_charge_limit_evaluate(PreciseBatteryChargeState state) {
  const uint8_t limit = shell_prefs_get_charge_limit_percent();
  if (limit < 100U) {
    s_stop_mpct = limit * 1000U;
  }

  // Do not carry a failed override across a disconnect.
  if (!state.is_plugged) {
    s_once_pending = false;
  }
  if (s_once_pending) {
    if (!prv_release_hold()) {
      return;
    }
    s_once_pending = false;
    s_state = ChargeLimitState_OncePlugged;
  }

  switch (s_state) {
    case ChargeLimitState_OnceWaitPlug:
      if (state.is_plugged) {
        s_state = ChargeLimitState_OncePlugged;
      }
      prv_set_timer(false);
      return;
    case ChargeLimitState_OncePlugged:
      if (!state.is_plugged) {
        s_state = ChargeLimitState_Idle;
      }
      prv_set_timer(false);
      return;
    case ChargeLimitState_Idle:
    case ChargeLimitState_Holding:
      break;
  }

  if (limit >= 100U || !state.is_plugged) {
    if (prv_release_hold()) {
      prv_set_timer(false);
    }
    return;
  }

  prv_set_timer(true);
#if defined(CONFIG_BOARD_OBELIX) || \
    (defined(CONFIG_BOARD_QEMU_PEBBLE) && defined(CONFIG_PLATFORM_EMERY))
  const uint32_t mpct = battery_state_get_millipercent();
#else
  const uint32_t mpct = state.pct * 1000U;
#endif
  const bool should_hold = (s_state == ChargeLimitState_Holding)
                               ? (mpct > (limit - CHARGE_RESUME_HYSTERESIS_PCT) * 1000U)
                               : (mpct >= limit * 1000U);
  if (should_hold) {
    // Reassert off while holding: fuel gauge can re-enable the charger after boot.
    if (pbl_charger_enable(CHARGER, false) == 0) {
      s_state = ChargeLimitState_Holding;
    }
  } else {
    prv_release_hold();
  }
}

bool battery_charge_limit_is_active(void) {
  return s_state == ChargeLimitState_Holding;
}

void battery_charge_limit_charge_once_to_full(void) {
  s_once_pending = !prv_release_hold();
  if (s_once_pending) {
    return;
  }
  s_state = battery_get_charge_state().is_plugged ? ChargeLimitState_OncePlugged
                                                  : ChargeLimitState_OnceWaitPlug;
  battery_charge_limit_refresh();
}

bool battery_charge_limit_is_once_to_full(void) {
  return s_state == ChargeLimitState_OnceWaitPlug || s_state == ChargeLimitState_OncePlugged;
}
