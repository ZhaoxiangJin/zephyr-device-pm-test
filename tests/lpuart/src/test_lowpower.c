/*
 * Copyright 2026 NXP
 * SPDX-License-Identifier: Apache-2.0
 */

#include <inttypes.h>
#include <zephyr/drivers/hwinfo.h>
#include <zephyr/sys/atomic.h>

#include <pm_test/lowpower.h>
#include <pm_test/state.h>

#include "lpuart_test.h"

static atomic_t entries;
static atomic_t swept_entries;
static atomic_t exits;

static void state_entry(enum pm_state state)
{
	enum pm_device_state device_state;
	const enum pm_device_state expected = IS_ENABLED(CONFIG_PM_TEST_LAYER_DPD)
						      ? PM_DEVICE_STATE_OFF
						      : PM_DEVICE_STATE_SUSPENDED;

	if (state == PM_TEST_TRANSITION_STATE) {
		atomic_inc(&entries);
		if (pm_device_state_get(DUT, &device_state) == 0 && device_state == expected) {
			atomic_inc(&swept_entries);
		}
	}
}

static void state_exit(enum pm_state state)
{
	if (state == PM_TEST_TRANSITION_STATE) {
		atomic_inc(&exits);
	}
}

static struct pm_notifier notifier = {
	.state_entry = state_entry,
	.state_exit = state_exit,
};

ZTEST(lpuart_pm, test_loopback_after_low_power)
{
	uint32_t baud;
	uint32_t parity;
	bool gate_open;
#ifdef CONFIG_PM_TEST_LAYER_DPD
	uint32_t reset_cause;
#endif

	zassert_pm_state(DUT, PM_DEVICE_STATE_ACTIVE);
	lpuart_set_nondefault_config();
	lpuart_check_loopback();
	baud = DUT_BASE->BAUD;
	parity = DUT_BASE->CTRL & DUT_PARITY_MASK;
	zassert_equal(parity, LPUART_CTRL_PE_MASK, "Even parity was not programmed");
#ifdef CONFIG_PM_TEST_LAYER_DPD
	zassert_ok(hwinfo_clear_reset_cause(), "Could not clear the boot reset cause");
	zassert_ok(hwinfo_get_reset_cause(&reset_cause));
	zassert_equal(reset_cause & RESET_LOW_POWER_WAKE, 0U, "Stale low-power wake reset");
#endif
	pm_test_console_quiesce();

	atomic_clear(&entries);
	atomic_clear(&swept_entries);
	atomic_clear(&exits);
	pm_notifier_register(&notifier);
	pm_test_enter_transition();
	gate_open = lpuart_gate_is_open();
	pm_test_console_resume(PM_TEST_CONSOLE_REINIT_PINMUX);
	zassert_ok(pm_notifier_unregister(&notifier));

	zassert_true(atomic_get(&entries) > 0, "No PM entry for %s", PM_TEST_TRANSITION_NAME);
	zassert_equal(atomic_get(&swept_entries), atomic_get(&entries),
		      "UART was not quiesced by the PM sweep before %s", PM_TEST_TRANSITION_NAME);
	zassert_equal(atomic_get(&exits), atomic_get(&entries), "Unpaired PM notifications");
#ifdef CONFIG_PM_TEST_LAYER_DPD
	zassert_ok(hwinfo_get_reset_cause(&reset_cause), "Could not read the wake reset cause");
	zassert_not_equal(reset_cause & RESET_LOW_POWER_WAKE, 0U,
			  "No new low-power wake reset (cause 0x%08" PRIx32 ")", reset_cause);
#endif
	zassert_true(gate_open, "UART clock was off after %s", PM_TEST_TRANSITION_NAME);
	zassert_pm_state(DUT, PM_DEVICE_STATE_ACTIVE);
	zassert_equal(DUT_BASE->BAUD, baud, "Non-default baud configuration was lost");
	zassert_equal(DUT_BASE->CTRL & DUT_PARITY_MASK, parity, "Non-default parity was lost");
	lpuart_check_loopback();
}
