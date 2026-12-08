/*
 * Copyright 2026 NXP
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/ztest.h>

#include <pm_test/layer.h>
#include <pm_test/state.h>

#include "vref.h"

BUILD_ASSERT(DT_PROP_OR(VREF_NODE, regulator_boot_on, 0) ||
	     DT_PROP_OR(VREF_NODE, regulator_always_on, 0),
	     "The boot-enabled test requires an initially enabled VREF");

static void *vref_boot_setup(void)
{
	(void)pm_test_setup();
	vref_report_configuration();
	vref_report_hw("at boot");
	return NULL;
}

ZTEST(vref_boot, test_initial_output_constraints)
{
	zassert_true(device_is_ready(VREF_DEV), "%s is not ready", VREF_DEV->name);
	zassert_pm_state(VREF_DEV, PM_DEVICE_STATE_ACTIVE);
	zassert_true(regulator_is_enabled(VREF_DEV), "boot output was not enabled");
	zassert_true(vref_config_bits_present(), "boot configuration missing");
	zassert_true(vref_output_stable(), "boot output is not stable");
	zassert_true(vref_mode_is_configured(), "boot output mode was not applied");
	vref_assert_constraints(true);

	zassert_ok(regulator_enable(VREF_DEV));
	zassert_ok(regulator_disable(VREF_DEV));
	vref_assert_constraints(true);

	zassert_ok(regulator_disable(VREF_DEV));
#if DT_PROP_OR(VREF_NODE, regulator_always_on, 0)
	zassert_true(vref_output_stable(), "always-on output was disabled");
	vref_assert_constraints(true);
#else
	zassert_false(regulator_is_enabled(VREF_DEV), "boot reference was not released");
	zassert_true(vref_output_disabled(), "last disable left the boot output enabled");
	vref_assert_constraints(false);
	for (unsigned int i = 0U; i < 2U; i++) {
		zassert_ok(regulator_enable(VREF_DEV));
		vref_assert_constraints(true);
		zassert_ok(regulator_disable(VREF_DEV));
		vref_assert_constraints(false);
	}
#endif
}

ZTEST_SUITE(vref_boot, NULL, vref_boot_setup, NULL, NULL, NULL);
