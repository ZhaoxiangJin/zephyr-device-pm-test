/*
 * Copyright 2026 NXP
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef LPUART_TEST_H_
#define LPUART_TEST_H_

#include <zephyr/device.h>
#include <zephyr/drivers/uart.h>
#include <fsl_lpuart.h>

#define DUT_NODE DT_NODELABEL(lpuart_pm_test)
#define DUT DEVICE_DT_GET(DUT_NODE)
#define DUT_BASE ((LPUART_Type *)DT_REG_ADDR(DUT_NODE))
#define DUT_ENABLE_MASK (LPUART_CTRL_TE_MASK | LPUART_CTRL_RE_MASK)
#define DUT_PARITY_MASK (LPUART_CTRL_PE_MASK | LPUART_CTRL_PT_MASK)

bool lpuart_gate_is_open(void);
void lpuart_check_suspended(void);
void lpuart_set_nondefault_config(void);
void lpuart_check_loopback(void);
void lpuart_start_async_rx(void);
void lpuart_check_async_loopback(void);

#endif /* LPUART_TEST_H_ */
