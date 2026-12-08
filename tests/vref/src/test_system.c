/*
 * Copyright 2026 NXP
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/pm/device_runtime.h>
#include <zephyr/ztest.h>

#include "vref.h"

ZTEST(vref_pm, test_system_constraints_follow_output)
{
	vref_assert_constraints(false);
	zassert_ok(regulator_enable(VREF_DEV));
	zassert_ok(regulator_enable(VREF_DEV));
	vref_assert_constraints(true);
	zassert_ok(regulator_disable(VREF_DEV));
	vref_assert_constraints(true);
	zassert_ok(regulator_disable(VREF_DEV));
	vref_assert_constraints(false);
}

ZTEST(vref_pm, test_system_active_registers_do_not_hold_output_constraint)
{
	zassert_ok(pm_device_runtime_get(VREF_DEV));
	zassert_true(vref_output_disabled());
	vref_assert_constraints(false);
	zassert_ok(regulator_enable(VREF_DEV));
	vref_assert_constraints(true);
	zassert_ok(regulator_disable(VREF_DEV));
	vref_assert_constraints(false);
	zassert_ok(pm_device_runtime_put(VREF_DEV));
}
