/*
 * Copyright 2026 NXP
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief The runtime layer: who holds the reference, and what a put() can do.
 *
 * The driver takes no runtime reference of its own -- a running watchdog has no
 * completion event to release one at -- so with
 * PM_DEVICE_RUNTIME_DEFAULT_ENABLE the device boots SUSPENDED with its bus
 * clock gated. Both are observed before the suite setup takes the reference
 * for the shared running session.
 *
 * A final synchronous put pauses the installed session. A later get restores
 * access and continues its remaining countdown without a reload.
 */

#include <zephyr/pm/device.h>
#include <zephyr/pm/device_runtime.h>
#include <zephyr/ztest.h>

#include <pm_test/state.h>

#include "wwdt.h"

static struct {
  enum pm_device_state boot_state;
  bool gate_at_boot;
} unreferenced;

int wwdt_layer_before_start(void) {
  (void)pm_device_state_get(wwdt_dev, &unreferenced.boot_state);
  unreferenced.gate_at_boot = wwdt_gate_is_open();

  return 0;
}

ZTEST(wwdt_pm, test_runtime_boots_inactive) {
  zassert_true(unreferenced.boot_state == PM_DEVICE_STATE_SUSPENDED ||
                   unreferenced.boot_state == PM_DEVICE_STATE_OFF,
               "%s: booted %s with no consumer", wwdt_dev->name,
               pm_device_state_str(unreferenced.boot_state));
  zassert_false(unreferenced.gate_at_boot,
                "%s: booted suspended with its bus clock open", wwdt_dev->name);

}

ZTEST(wwdt_pm, test_runtime_put_get_preserves_remaining_count) {
  struct wwdt_image before;
  struct wwdt_image after;
  uint32_t tv_before;
  uint32_t tv_after;

  zassert_pm_state(wwdt_dev, PM_DEVICE_STATE_ACTIVE);
  zassert_equal(pm_device_runtime_usage(wwdt_dev), 1);
  k_busy_wait(5000);
  wwdt_image_read(&before);
  tv_before = wwdt_tv();

  zassert_ok(pm_device_runtime_put(wwdt_dev));
  zassert_equal(pm_device_runtime_usage(wwdt_dev), 0);
  zassert_pm_state(wwdt_dev, PM_DEVICE_STATE_SUSPENDED);
  zassert_false(wwdt_gate_is_open());
  zassert_true(wwdt_clock_is_halted());
  k_busy_wait(200000);
  zassert_true(wwdt_clock_is_halted());

  zassert_ok(pm_device_runtime_get(wwdt_dev));
  zassert_equal(pm_device_runtime_usage(wwdt_dev), 1);
  zassert_pm_state(wwdt_dev, PM_DEVICE_STATE_ACTIVE);
  zassert_true(wwdt_gate_is_open());
  zassert_false(wwdt_clock_is_halted());
  k_busy_wait(2000);
  tv_after = wwdt_tv();
  wwdt_image_read(&after);
  zassert_true(wwdt_image_equal(&before, &after));
  zassert_true(tv_after <= tv_before, "runtime get reloaded the countdown");
  zassert_true(tv_before - tv_after < before.tc / (WWDT_TIMEOUT_MS / 100U),
               "runtime-suspended countdown advanced");
  zassert_true(wwdt_counting());
  zassert_ok(wwdt_feed_and_verify());
  zassert_false(wwdt_expired());
}
