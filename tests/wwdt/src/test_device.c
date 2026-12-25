/*
 * Copyright 2026 NXP
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief The device layer: the driver's PM callback, driven directly.
 *
 * Before the watchdog runs, an idle WWDT is all the callback can act on:
 * SUSPEND hands back its bus clock and RESUME takes it again, TURN_ON leaves
 * the clock with the RESUME that follows it.
 *
 * A running watchdog rejects SUSPEND and continues counting.
 *
 * What this layer cannot do is hand TURN_ON a block that really came back from
 * reset: MOD[WDEN] cannot be cleared to stand in for one. That claim is the dpd
 * layer's.
 */

#include <errno.h>
#include <zephyr/pm/device.h>
#include <zephyr/ztest.h>

#include <pm_test/state.h>

#include "wwdt.h"

/* What the device looked like before the watchdog ran, recorded from the suite
 * setup. */
static struct {
  enum pm_device_state boot_state;
  bool gate_at_boot;
  int suspend_rc;
  bool gate_suspended;
  int turn_off_rc;
  int turn_on_rc;
  bool gate_after_turn_on;
  int resume_rc;
  bool gate_resumed;
  bool enabled_resumed;
} idle;

int wwdt_layer_before_start(void) {
  struct wwdt_image img = {0};
  int ret;

  (void)pm_device_state_get(wwdt_dev, &idle.boot_state);
  idle.gate_at_boot = wwdt_gate_is_open();

  ret = wwdt_install();
  if (ret != 0) {
    return ret;
  }
  idle.suspend_rc = pm_device_action_run(wwdt_dev, PM_DEVICE_ACTION_SUSPEND);
  idle.gate_suspended = wwdt_gate_is_open();

  idle.turn_off_rc = pm_device_action_run(wwdt_dev, PM_DEVICE_ACTION_TURN_OFF);
  idle.turn_on_rc = pm_device_action_run(wwdt_dev, PM_DEVICE_ACTION_TURN_ON);
  idle.gate_after_turn_on = wwdt_gate_is_open();

  idle.resume_rc = pm_device_action_run(wwdt_dev, PM_DEVICE_ACTION_RESUME);
  idle.gate_resumed = wwdt_gate_is_open();
  if (idle.gate_resumed) {
    wwdt_image_read(&img);
  }
  idle.enabled_resumed = wwdt_image_enabled(&img);
  return 0;
}

ZTEST(wwdt_pm, test_device_idle_watchdog_releases_its_clock) {
  zassert_equal(idle.boot_state, PM_DEVICE_STATE_ACTIVE,
                "%s: booted %s, not active", wwdt_dev->name,
                pm_device_state_str(idle.boot_state));
  zassert_true(idle.gate_at_boot,
               "%s: the bus clock is gated on an active device",
               wwdt_dev->name);

  zassert_ok(idle.suspend_rc, "%s: SUSPEND failed (%d)", wwdt_dev->name,
             idle.suspend_rc);
  zassert_false(idle.gate_suspended,
                "%s: SUSPEND left the bus clock of an idle watchdog open",
                wwdt_dev->name);

  zassert_ok(idle.turn_off_rc, "%s: TURN_OFF failed (%d)", wwdt_dev->name,
             idle.turn_off_rc);
  zassert_ok(idle.turn_on_rc, "%s: TURN_ON failed (%d)", wwdt_dev->name,
             idle.turn_on_rc);
  zassert_false(idle.gate_after_turn_on,
                "%s: TURN_ON left the bus clock of an idle watchdog open",
                wwdt_dev->name);

  zassert_ok(idle.resume_rc, "%s: RESUME failed (%d)", wwdt_dev->name,
             idle.resume_rc);
  zassert_true(idle.gate_resumed, "%s: RESUME did not take the bus clock back",
               wwdt_dev->name);
  zassert_false(idle.enabled_resumed,
                "%s: the watchdog runs without a wdt_setup()", wwdt_dev->name);
}

ZTEST(wwdt_pm, test_device_running_watchdog_rejects_suspend) {
  struct wwdt_image before;
  struct wwdt_image after;
  uint32_t tv_before;
  uint32_t tv_after;

  zassert_true(pm_device_is_busy(wwdt_dev), "running watchdog not marked busy");
  k_busy_wait(5000);
  wwdt_image_read(&before);
  tv_before = wwdt_tv();

  zassert_equal(pm_device_action_run(wwdt_dev, PM_DEVICE_ACTION_SUSPEND),
                -ENOTSUP);
  zassert_pm_state(wwdt_dev, PM_DEVICE_STATE_ACTIVE);
  zassert_true(pm_device_is_busy(wwdt_dev), "rejected suspend cleared busy");
  zassert_true(wwdt_gate_is_open(), "rejected suspend gated register access");
  zassert_false(wwdt_clock_is_halted(), "rejected suspend halted the clock");

  tv_after = wwdt_tv();
  wwdt_image_read(&after);
  zassert_true(wwdt_image_equal(&after, &before),
               "rejected suspend changed the installed configuration");
  zassert_true(tv_after <= tv_before, "rejected suspend reloaded the countdown");
  zassert_true(wwdt_counting(), "watchdog stopped counting after rejected suspend");
}
