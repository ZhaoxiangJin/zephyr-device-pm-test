# LPUART device PM

The full campaign uses one primary, internal-flash target per MCXN/MCXA board:
**12 boards × 6 layers = 72 build-and-run configurations**. No external
loopback wiring is needed and the UART under test is never the console.

| Boards | Device under test |
|---|---|
| FRDM-MCXN236, FRDM-MCXN947 CPU0, MCX-N5XX-EVK CPU0, MCX-N9XX-EVK CPU0 | LP_FLEXCOMM2 LPUART |
| FRDM-MCXA153, FRDM-MCXA287, FRDM-MCXA577 | LPUART2 |
| FRDM-MCXA156 | LPUART1 |
| FRDM-MCXA266, FRDM-MCXA346, FRDM-MCXA366 | LPUART3 |
| FRDM-MCXA344 | LPUART0, internal loopback without pad muxing |

The overlays reuse the board's UART pinctrl and the SoC's named DMA routes
where applicable. On MCXN, the test checks that suspending the UART leaves
the LP_FLEXCOMM clock available to other functions.

| Layer | Observation |
|---|---|
| `baseline` | Byte-for-byte polling loopback with runtime-configured framing. |
| `device` | Armed IRQ RX and active DMA RX veto suspend. An explicit off/on cycle with a deliberate UART reset between actions restores the non-default baud/framing before another polling and DMA loopback. MCXN exercises the parent domain's action forwarding. |
| `runtime` | An application-owned reference covers a DMA session; a busy final put returns the reference. A new get does not re-arm completed RX. Polling finishes the byte before an immediate final put. |
| `system` | Enabling/disabling IRQ receive takes/releases the device's Deep Sleep policy constraint. |
| `sysmanaged` | The system sweep restores the UART across Deep Sleep. |
| `dpd` | The UART is exercised before and after the board's Deep Power Down transition. |

Clock assertions read the SoC gate, not UART registers behind a closed gate.
The `device` layer deliberately erases UART state and checks a second `TURN_ON`
even without low-power wake hardware. The `dpd` layer checks the real wake path;
register replay by itself is not a measurement of current or rail collapse.
The common snippet supplies the retained RAM layout for MCXN and MCXAxx7.

From the Zephyr west workspace:

```sh
west build -b frdm_mcxn947/mcxn947/cpu0 zephyr-device-pm-test/tests/lpuart -S pm-device
west build -b frdm_mcxa156 zephyr-device-pm-test/tests/lpuart -S pm-runtime
```
