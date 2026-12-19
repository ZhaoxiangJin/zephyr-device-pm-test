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

The Zephyr driver baseline for this case is `enable-mcx-lpuart-device-pm`
at `55f324684e29`, with the `hal_nxp` revision pinned by its `west.yml`.
[DaPeng job 2402952](https://dapeng.nxp.com/app/request/2402952/testcases/) built
and passed all 72 configurations on hardware. All 108 ztest cases passed, and
each UART RunID matched its compiled image. See the [per-target result](../../results/lpuart.json)
for the exact Zephyr CI and test harness commits.

| Layer | Observation |
|---|---|
| `baseline` | Byte-for-byte polling loopback with runtime-configured framing. |
| `device` | Armed IRQ RX and active DMA RX veto suspend. An explicit off/on cycle with a deliberate UART reset between actions restores the non-default baud/framing before another polling and DMA loopback. MCXN exercises the parent domain's action forwarding. |
| `runtime` | Polling TX resumes the UART and releases its reference only after the byte is sent, without changing any caller-held reference. Polling RX and DMA still use caller-owned references. A busy final put returns the reference, and a new get does not re-arm completed RX. |
| `system` | IRQ RX and DMA RX each take the Deep Sleep policy constraint when armed and release it when stopped. |
| `sysmanaged` | The PM notifications report a complete Deep Sleep transition. The UART is `SUSPENDED` at entry, and its baud rate, parity and loopback work after resume. |
| `dpd` | The UART is `OFF` at PM entry and the CPU comes back with a fresh `RESET_LOW_POWER_WAKE` cause. The UART's clock, configuration and loopback work after resume. |

Clock assertions read the SoC gate, not UART registers behind a closed gate.
The `device` layer deliberately erases UART state and checks a second `TURN_ON`
even without low-power wake hardware. In the runtime-managed layers, the
separate reporting UART holds a reference from boot through the ztest result;
it does not hold a reference to the device under test. The `runtime` layer
also checks that a rejected reconfiguration leaves the UART usable.
The `dpd` layer clears the sticky reset cause before entry so a refused
transition cannot pass as a wake. It does not measure current or rail collapse
or test UART as the wake source. The common snippet supplies the retained
RAM layout for MCXN, FRDM-MCXA287 and FRDM-MCXA577.

From the Zephyr west workspace:

```sh
west build -b frdm_mcxn947/mcxn947/cpu0 zephyr-device-pm-test/tests/lpuart -S pm-device
west build -b frdm_mcxa156 zephyr-device-pm-test/tests/lpuart -S pm-runtime
west build -b frdm_mcxa287 zephyr-device-pm-test/tests/lpuart -S pm-dpd -- -DCONFIG_HWINFO=y
```
