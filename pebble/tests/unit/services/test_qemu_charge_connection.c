/* SPDX-FileCopyrightText: 2026 PebbleOS contributors */
/* SPDX-License-Identifier: Apache-2.0 */
#include <pbl_test.h>
#include <pbl/drivers/power/charger.h>
#include <pbl/drivers/power/charger/sim.h>

extern const struct pbl_charger pbl_charger_sim;

void pbl_charger_report_online_changed(const struct pbl_charger *charger) {}
const struct pbl_device_class pbl_charger_class;
int pbl_charger_dev_init(const struct pbl_device *dev) {
  return 0;
}

static void prv_get_status(enum pbl_charger_status *status) {
  pbl_test_assert_eq(pbl_charger_sim.ops->get_status(&pbl_charger_sim, status), 0);
}

PBL_TEST(qemu_charge_connection, charger_disable_preserves_usb_connection) {
  enum pbl_charger_status status;
  bool online;

  pbl_charger_sim_set(80, 4000, true);

  pbl_test_assert_eq(pbl_charger_sim.ops->enable(&pbl_charger_sim, false), 0);
  pbl_test_assert_eq(pbl_charger_sim.ops->is_online(&pbl_charger_sim, &online), 0);
  pbl_test_assert(online);
  prv_get_status(&status);
  pbl_test_assert_eq(status, PBL_CHARGER_STATUS_UNKNOWN);

  pbl_test_assert_eq(pbl_charger_sim.ops->enable(&pbl_charger_sim, true), 0);
  prv_get_status(&status);
  pbl_test_assert_eq(status, PBL_CHARGER_STATUS_CONSTANT_CURRENT);
}
