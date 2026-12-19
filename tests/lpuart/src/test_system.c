/*
 * Copyright 2026 NXP
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/pm/device_runtime.h>
#include <zephyr/pm/policy.h>
#include <zephyr/ztest.h>
#include <pm_test/lowpower.h>

#include "lpuart_test.h"

ZTEST(lpuart_pm, test_rx_session_holds_disabling_states)
{
	const struct device *console = DEVICE_DT_GET(DT_CHOSEN(zephyr_console));
	const enum pm_state state = PM_STATE_SUSPEND_TO_IDLE;
	bool before;
	bool armed;
	bool after;

	zassert_true(pm_policy_device_is_disabling_state(DUT, state, 0));
	zassert_ok(pm_device_runtime_get(console));
	zassert_ok(pm_device_runtime_get(DUT));
	lpuart_set_nondefault_config();
	lpuart_check_loopback();
	pm_test_console_quiesce();

	before = pm_policy_state_lock_is_active(state, 0);
	uart_irq_rx_enable(DUT);
	armed = pm_policy_state_lock_is_active(state, 0);
	uart_irq_rx_disable(DUT);
	after = pm_policy_state_lock_is_active(state, 0);

	zassert_ok(pm_device_runtime_put(DUT));
	lpuart_check_suspended();
	zassert_ok(pm_device_runtime_put(console));
	zassert_false(before, "Another device already locked Deep Sleep");
	zassert_true(armed, "Armed reception did not lock Deep Sleep");
	zassert_false(after, "Stopping reception did not release its lock");
}
