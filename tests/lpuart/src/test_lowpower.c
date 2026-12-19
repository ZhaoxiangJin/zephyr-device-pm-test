/*
 * Copyright 2026 NXP
 * SPDX-License-Identifier: Apache-2.0
 */

#include <pm_test/lowpower.h>
#include <pm_test/state.h>

#include "lpuart_test.h"

ZTEST(lpuart_pm, test_loopback_after_low_power)
{
	uint32_t baud;
	bool gate_open;

	zassert_pm_state(DUT, PM_DEVICE_STATE_ACTIVE);
	lpuart_set_nondefault_config();
	lpuart_check_loopback();
	baud = DUT_BASE->BAUD;
	pm_test_console_quiesce();

	pm_test_enter_transition();
	gate_open = lpuart_gate_is_open();
	pm_test_console_resume(PM_TEST_CONSOLE_REINIT_PINMUX);

	zassert_true(gate_open, "UART clock was off after %s", PM_TEST_TRANSITION_NAME);
	zassert_pm_state(DUT, PM_DEVICE_STATE_ACTIVE);
	zassert_equal(DUT_BASE->BAUD, baud, "Non-default framing was lost");
	lpuart_check_loopback();
}
