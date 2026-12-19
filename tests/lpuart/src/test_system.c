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
	const enum pm_state state = PM_STATE_SUSPEND_TO_IDLE;
	bool before;
	bool irq_locked;
	bool irq_released;
	bool dma_locked;
	bool dma_released;

	zassert_true(pm_policy_device_is_disabling_state(DUT, state, 0));
	zassert_ok(pm_device_runtime_get(DUT));
	lpuart_set_nondefault_config();
	lpuart_check_loopback();
	pm_test_console_quiesce();

	before = pm_policy_state_lock_is_active(state, 0);
	uart_irq_rx_enable(DUT);
	irq_locked = pm_policy_state_lock_is_active(state, 0);
	uart_irq_rx_disable(DUT);
	irq_released = !pm_policy_state_lock_is_active(state, 0);

	lpuart_start_async_rx();
	dma_locked = pm_policy_state_lock_is_active(state, 0);
	zassert_ok(uart_rx_disable(DUT));
	dma_released = !pm_policy_state_lock_is_active(state, 0);

	zassert_ok(pm_device_runtime_put(DUT));
	lpuart_check_suspended();
	zassert_false(before, "Another device already locked Deep Sleep");
	zassert_true(irq_locked, "IRQ RX did not lock Deep Sleep");
	zassert_true(irq_released, "Stopping IRQ RX did not release its lock");
	zassert_true(dma_locked, "DMA RX did not lock Deep Sleep");
	zassert_true(dma_released, "Stopping DMA RX did not release its lock");
}
