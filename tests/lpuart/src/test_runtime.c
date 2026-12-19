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
	struct uart_config rejected;
	unsigned char byte;
	uint32_t baud;

	zassert_true(pm_device_runtime_is_enabled(DUT));
	zassert_equal(pm_device_runtime_usage(DUT), 0);
	zassert_ok(pm_device_state_get(DUT, &state));
	zassert_true(state == PM_DEVICE_STATE_OFF || state == PM_DEVICE_STATE_SUSPENDED);

	uart_poll_out(DUT, 0x5a);
	zassert_equal(pm_device_runtime_usage(DUT), 0);
	zassert_pm_state(DUT, PM_DEVICE_STATE_SUSPENDED);
	lpuart_check_suspended();
	zassert_equal(uart_poll_in(DUT, &byte), -1);

	zassert_ok(pm_device_runtime_get(DUT));
	zassert_pm_state(DUT, PM_DEVICE_STATE_ACTIVE);
	zassert_ok(uart_poll_in(DUT, &byte));
	zassert_equal(byte, 0x5a, "Polling TX did not send from an idle UART");
	lpuart_set_nondefault_config();
	baud = DUT_BASE->BAUD;
	zassert_ok(uart_config_get(DUT, &rejected));
	rejected.data_bits = UART_CFG_DATA_BITS_9;
	zassert_equal(uart_configure(DUT, &rejected), -ENOTSUP);
	zassert_equal(DUT_BASE->BAUD, baud);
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
	/* Polling TX must leave the caller's reference held. */
	uart_poll_out(DUT, 0x5a);
	zassert_not_equal(DUT_BASE->STAT & LPUART_STAT_TC_MASK, 0U);
	zassert_equal(pm_device_runtime_usage(DUT), 1);
	zassert_ok(pm_device_runtime_put(DUT));
	lpuart_check_suspended();
}
