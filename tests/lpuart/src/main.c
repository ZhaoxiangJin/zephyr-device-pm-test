/*
 * Copyright 2026 NXP
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <string.h>

#include <zephyr/devicetree/dma.h>
#include <zephyr/dt-bindings/clock/mcux_lpc_syscon_clock.h>
#include <zephyr/init.h>
#include <zephyr/pm/device_runtime.h>
#include <zephyr/ztest.h>
#include <fsl_clock.h>
#include <pm_test/layer.h>

#include "lpuart_test.h"

static const uint8_t tx_data[] __aligned(32) = {0x51, 0x27, 0xa2, 0x84};
static uint8_t rx_data[sizeof(tx_data)] __aligned(32);
K_SEM_DEFINE(tx_done, 0, 1);
K_SEM_DEFINE(rx_disabled, 0, 1);

#if defined(CONFIG_SOC_FAMILY_MCXA)
#define DUT_FIRST_CLOCK MCUX_LPUART0_CLK
#elif defined(CONFIG_SOC_FAMILY_MCXN)
#define DUT_FIRST_CLOCK MCUX_FLEXCOMM0_CLK
#else
#error "A clock gate observation is required for the selected LPUART test target"
#endif

#define DUT_CLOCK_INDEX (DT_CLOCKS_CELL(DUT_NODE, name) - DUT_FIRST_CLOCK)
static const clock_ip_name_t lpuart_gates[] = LPUART_CLOCKS;

BUILD_ASSERT(!DT_SAME_NODE(DUT_NODE, DT_CHOSEN(zephyr_console)));
BUILD_ASSERT(DT_PROP(DUT_NODE, nxp_loopback));
BUILD_ASSERT(DUT_CLOCK_INDEX >= 0 && DUT_CLOCK_INDEX < ARRAY_SIZE(lpuart_gates));
BUILD_ASSERT(DT_DMAS_HAS_NAME(DUT_NODE, rx) && DT_DMAS_HAS_NAME(DUT_NODE, tx));
BUILD_ASSERT(DT_NODE_HAS_STATUS_OKAY(DT_DMAS_CTLR_BY_NAME(DUT_NODE, rx)));
BUILD_ASSERT(DT_NODE_HAS_STATUS_OKAY(DT_DMAS_CTLR_BY_NAME(DUT_NODE, tx)));

#ifdef CONFIG_PM_DEVICE_RUNTIME
static int reporting_console_status;

static int lpuart_hold_reporting_console(void)
{
	const struct device *console = DEVICE_DT_GET(DT_CHOSEN(zephyr_console));

	/* Keep the reporting UART active from the boot banner through the final result. */
	reporting_console_status = device_is_ready(console) ? pm_device_runtime_get(console)
							   : -ENODEV;
	return reporting_console_status;
}

SYS_INIT(lpuart_hold_reporting_console, POST_KERNEL, 99);
#endif

bool lpuart_gate_is_open(void)
{
	const clock_ip_name_t gate = lpuart_gates[DUT_CLOCK_INDEX];

#if defined(CONFIG_SOC_FAMILY_MCXA)
	const volatile uint32_t *reg =
		(const volatile uint32_t *)((uintptr_t)&MRCC0->MRCC_GLB_CC0 +
					    CLK_GATE_REG_OFFSET(gate));

	return (*reg & BIT(CLK_GATE_BIT_SHIFT(gate))) != 0U;
#else
	return ((&SYSCON->AHBCLKCTRL0)[CLK_GATE_ABSTRACT_REG_OFFSET(gate)] &
		BIT(CLK_GATE_ABSTRACT_BITS_SHIFT(gate))) != 0U;
#endif
}

void lpuart_check_suspended(void)
{
	if (IS_ENABLED(CONFIG_SOC_FAMILY_MCXN)) {
		zassert_true(lpuart_gate_is_open(), "The shared LP_FLEXCOMM clock was gated");
		zassert_equal(DUT_BASE->CTRL & DUT_ENABLE_MASK, 0U, "UART still enabled");
	} else {
		zassert_false(lpuart_gate_is_open(), "The dedicated UART clock is still on");
	}
	zassert_equal(uart_rx_disable(DUT), -EFAULT,
		      "A suspended device must refuse RX shutdown without accessing registers");
}

void lpuart_set_nondefault_config(void)
{
	const struct uart_config cfg = {
		.baudrate = 57600,
		.parity = UART_CFG_PARITY_EVEN,
		.stop_bits = UART_CFG_STOP_BITS_1,
		.data_bits = UART_CFG_DATA_BITS_8,
		.flow_ctrl = UART_CFG_FLOW_CTRL_NONE,
	};

	zassert_ok(uart_configure(DUT, &cfg));
}

void lpuart_check_loopback(void)
{
	unsigned char byte;

	zassert_true(lpuart_gate_is_open(), "UART clock is off");
	zassert_equal(DUT_BASE->CTRL & DUT_ENABLE_MASK, DUT_ENABLE_MASK);

	for (size_t i = 0; i < ARRAY_SIZE(tx_data); i++) {
		uart_poll_out(DUT, tx_data[i]);
		zassert_not_equal(DUT_BASE->STAT & LPUART_STAT_TC_MASK, 0U,
				  "Byte %zu still shifting at return", i);
		zassert_true(WAIT_FOR(uart_poll_in(DUT, &byte) == 0, 25000U, k_busy_wait(10U)),
			     "Timed out waiting for byte %zu", i);
		zassert_equal(byte, tx_data[i], "Unexpected byte at %zu", i);
	}
}

static void async_callback(const struct device *dev, struct uart_event *evt, void *user_data)
{
	ARG_UNUSED(dev);
	ARG_UNUSED(user_data);

	if (evt->type == UART_TX_DONE) {
		k_sem_give(&tx_done);
	} else if (evt->type == UART_RX_DISABLED) {
		k_sem_give(&rx_disabled);
	}
}

void lpuart_start_async_rx(void)
{
	k_sem_reset(&tx_done);
	k_sem_reset(&rx_disabled);
	memset(rx_data, 0, sizeof(rx_data));
	zassert_ok(uart_callback_set(DUT, async_callback, NULL));
	zassert_ok(uart_rx_enable(DUT, rx_data, sizeof(rx_data), SYS_FOREVER_US));
}

void lpuart_check_async_loopback(void)
{
	zassert_ok(uart_tx(DUT, tx_data, sizeof(tx_data), SYS_FOREVER_US));
	zassert_ok(k_sem_take(&tx_done, K_MSEC(100)), "No wire-complete event");
	zassert_ok(k_sem_take(&rx_disabled, K_MSEC(100)), "RX buffer did not complete");
	zassert_mem_equal(rx_data, tx_data, sizeof(tx_data));
}

static void before(void *fixture)
{
	ARG_UNUSED(fixture);
#ifdef CONFIG_PM_DEVICE_RUNTIME
	zassert_ok(reporting_console_status, "Could not acquire the reporting UART");
#endif
	zassert_true(device_is_ready(DUT), "UART is not ready");
}

ZTEST_SUITE(lpuart_pm, NULL, pm_test_setup, before, NULL, NULL);

#ifndef CONFIG_PM_DEVICE_RUNTIME
ZTEST(lpuart_pm, test_polling_loopback)
{
	lpuart_set_nondefault_config();
	lpuart_check_loopback();
}
#endif
