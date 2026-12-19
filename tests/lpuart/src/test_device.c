/*
 * Copyright 2026 NXP
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <zephyr/drivers/clock_control.h>
#include <pm_test/state.h>

#include "lpuart_test.h"

#define DUT_CLOCK DEVICE_DT_GET(DT_CLOCKS_CTLR(DUT_NODE))
#define DUT_CLOCK_SUBSYS ((clock_control_subsys_t)DT_CLOCKS_CELL(DUT_NODE, name))

ZTEST(lpuart_pm, test_power_cycle_replays_configuration)
{
	const struct device *domain = DEVICE_DT_GET(DT_PHANDLE(DUT_NODE, power_domains));
	const struct device *pm_dev = IS_ENABLED(CONFIG_SOC_FAMILY_MCXN) ? domain : DUT;
	uint32_t baud;
	uint32_t parity;

	lpuart_set_nondefault_config();
	lpuart_check_loopback();
	baud = DUT_BASE->BAUD;
	parity = DUT_BASE->CTRL & DUT_PARITY_MASK;
	zassert_not_equal(baud & LPUART_BAUD_SBR_MASK, 0U);
	zassert_equal(parity, LPUART_CTRL_PE_MASK, "Even parity was not programmed");

	uart_irq_rx_enable(DUT);
	zassert_equal(pm_device_action_run(DUT, PM_DEVICE_ACTION_SUSPEND), -EBUSY);
	zassert_pm_state(DUT, PM_DEVICE_STATE_ACTIVE);
	uart_irq_rx_disable(DUT);

	zassert_ok(pm_device_action_run(DUT, PM_DEVICE_ACTION_SUSPEND));
	lpuart_check_suspended();
	if (pm_dev != DUT) {
		zassert_ok(pm_device_action_run(pm_dev, PM_DEVICE_ACTION_SUSPEND));
	}
	zassert_ok(pm_device_action_run(pm_dev, PM_DEVICE_ACTION_TURN_OFF));
	zassert_pm_state(DUT, PM_DEVICE_STATE_OFF);

	if (pm_dev == DUT) {
		zassert_ok(clock_control_on(DUT_CLOCK, DUT_CLOCK_SUBSYS));
		zassert_true(lpuart_gate_is_open());
	}
	LPUART_SoftwareReset(DUT_BASE);
	zassert_not_equal(DUT_BASE->BAUD, baud, "Reset did not erase the test configuration");
	if (pm_dev == DUT) {
		zassert_ok(clock_control_off(DUT_CLOCK, DUT_CLOCK_SUBSYS));
	}

	zassert_ok(pm_device_action_run(pm_dev, PM_DEVICE_ACTION_TURN_ON));
	zassert_pm_state(DUT, PM_DEVICE_STATE_SUSPENDED);
	lpuart_check_suspended();
	if (pm_dev != DUT) {
		zassert_ok(pm_device_action_run(pm_dev, PM_DEVICE_ACTION_RESUME));
	}
	zassert_ok(pm_device_action_run(DUT, PM_DEVICE_ACTION_RESUME));
	zassert_pm_state(DUT, PM_DEVICE_STATE_ACTIVE);
	zassert_true(lpuart_gate_is_open());
	zassert_equal(DUT_BASE->BAUD, baud);
	zassert_equal(DUT_BASE->CTRL & DUT_PARITY_MASK, parity, "Parity was not restored");
	lpuart_check_loopback();
	lpuart_start_async_rx();
	zassert_equal(pm_device_action_run(DUT, PM_DEVICE_ACTION_SUSPEND), -EBUSY);
	zassert_pm_state(DUT, PM_DEVICE_STATE_ACTIVE);
	lpuart_check_async_loopback();
}
