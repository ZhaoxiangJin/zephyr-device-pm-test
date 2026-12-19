/*
 * Copyright 2026 NXP
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <zephyr/pm/device_runtime.h>
#include <pm_test/state.h>

#include "lpuart_test.h"

ZTEST(lpuart_pm, test_runtime_reference_covers_transfer)
{
	enum pm_device_state state;

	zassert_true(pm_device_runtime_is_enabled(DUT));
	zassert_equal(pm_device_runtime_usage(DUT), 0);
	zassert_ok(pm_device_state_get(DUT, &state));
	zassert_true(state == PM_DEVICE_STATE_OFF || state == PM_DEVICE_STATE_SUSPENDED);

	zassert_ok(pm_device_runtime_get(DUT));
	zassert_pm_state(DUT, PM_DEVICE_STATE_ACTIVE);
	lpuart_set_nondefault_config();
	lpuart_check_loopback();
	lpuart_start_async_rx();
	zassert_equal(pm_device_runtime_put(DUT), -EBUSY);
	zassert_pm_state(DUT, PM_DEVICE_STATE_ACTIVE);
	zassert_equal(pm_device_runtime_usage(DUT), 1);
	lpuart_check_async_loopback();
	zassert_ok(pm_device_runtime_put(DUT));
	zassert_equal(pm_device_runtime_usage(DUT), 0);
	zassert_pm_state(DUT, PM_DEVICE_STATE_SUSPENDED);
	lpuart_check_suspended();

	zassert_ok(pm_device_runtime_get(DUT));
	zassert_true(lpuart_gate_is_open());
	zassert_equal(DUT_BASE->CTRL & LPUART_CTRL_RE_MASK, 0U,
		      "Resume unexpectedly re-armed the completed async RX");
	lpuart_set_nondefault_config();
	/* The console can put its reference immediately after polling a byte out. */
	uart_poll_out(DUT, 0x5a);
	zassert_not_equal(DUT_BASE->STAT & LPUART_STAT_TC_MASK, 0U);
	zassert_ok(pm_device_runtime_put(DUT));
	lpuart_check_suspended();
}
