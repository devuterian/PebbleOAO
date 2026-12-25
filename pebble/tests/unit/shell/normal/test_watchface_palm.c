/* SPDX-FileCopyrightText: 2026 PebbleOS contributors */
/* SPDX-License-Identifier: Apache-2.0 */

#include <pbl_test.h>
#include <pebble/shell/normal/watchface.h>
#include <pebble/graphics/ui/window_stack.h>
#include <pebble/ui/modals/modal_manager.h>
#include <pebble/process_management/app_manager.h>
#include "stubs_logging.h"

#include <string.h>

static PebbleProcessMd s_md;
static bool s_have_app, s_low_power, s_resetting, s_watchface;
static ProcessAppRunLevel s_run_level;
static int s_launch_count, s_pop_count, s_peek_count;
static ModalPriority s_pop_priority;
static const CompositorTransition *s_transition;

const PebbleProcessMd *app_manager_get_current_app_md(void) {
  return s_have_app ? &s_md : NULL;
}

bool low_power_is_active(void) { return s_low_power; }
bool factory_reset_ongoing(void) { return s_resetting; }
bool app_manager_is_watchface_running(void) { return s_watchface; }
ProcessAppRunLevel process_metadata_get_run_level(const PebbleProcessMd *md) {
  return s_run_level;
}
void watchface_launch_default(const CompositorTransition *transition) {
  s_launch_count++;
  s_transition = transition;
}
void modal_manager_pop_all_below_priority(ModalPriority priority) {
  s_pop_count++;
  s_pop_priority = priority;
}
void timeline_peek_dismiss(void) { s_peek_count++; }

static WindowStack s_modal_stacks[NumModalPriorities];
static uint32_t s_modal_counts[NumModalPriorities];
WindowStack *modal_manager_get_window_stack(ModalPriority priority) {
  return &s_modal_stacks[priority];
}
uint32_t window_stack_count(WindowStack *window_stack) {
  return s_modal_counts[window_stack - s_modal_stacks];
}

PBL_TEST_SETUP(watchface_palm) {
  s_have_app = true;
  s_low_power = s_resetting = s_watchface = false;
  s_run_level = ProcessAppRunLevelNormal;
  s_launch_count = s_pop_count = s_peek_count = 0;
  s_pop_priority = ModalPriorityInvalid;
  memset(s_modal_counts, 0, sizeof(s_modal_counts));
}

PBL_TEST(watchface_palm, app_returns_to_selected_watchface) {
  watchface_return_from_palm();
  pbl_test_assert_eq(s_launch_count, 1);
  pbl_test_assert(s_transition == NULL);
  pbl_test_assert_eq(s_pop_count, 1);
  pbl_test_assert_eq(s_pop_priority, ModalPriorityCritical);
  pbl_test_assert_eq(s_peek_count, 1);
}

PBL_TEST(watchface_palm, notification_dismissed_without_restarting_watchface) {
  s_watchface = true;
  watchface_return_from_palm();
  pbl_test_assert_eq(s_launch_count, 0);
  pbl_test_assert_eq(s_pop_count, 1);
  pbl_test_assert_eq(s_pop_priority, ModalPriorityCritical);
  pbl_test_assert_eq(s_peek_count, 1);
}

static void prv_assert_ignored(void) {
  watchface_return_from_palm();
  pbl_test_assert_eq(s_launch_count, 0);
  pbl_test_assert_eq(s_pop_count, 0);
  pbl_test_assert_eq(s_peek_count, 0);
}

PBL_TEST(watchface_palm, system_apps_are_not_interrupted) {
  s_run_level = ProcessAppRunLevelSystem;
  prv_assert_ignored();
  s_run_level = ProcessAppRunLevelCritical;
  prv_assert_ignored();
}

PBL_TEST(watchface_palm, low_power_is_not_interrupted) {
  s_low_power = true;
  prv_assert_ignored();
}

PBL_TEST(watchface_palm, factory_reset_is_not_interrupted) {
  s_resetting = true;
  prv_assert_ignored();
}

PBL_TEST(watchface_palm, no_app_is_ignored) {
  s_have_app = false;
  prv_assert_ignored();
}

PBL_TEST(watchface_palm, incoming_call_is_not_dismissed) {
  s_modal_counts[ModalPriorityPhone] = 1;
  prv_assert_ignored();
}

PBL_TEST(watchface_palm, dictation_is_not_dismissed) {
  s_modal_counts[ModalPriorityVoice] = 1;
  prv_assert_ignored();
}
