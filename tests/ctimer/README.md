# CTIMER device PM

Driver under test: `drivers/counter/counter_mcux_ctimer.c`, plus the CTIMER clock gate
in `drivers/clock_control/clock_control_mcux_syscon.c` which the PM callbacks rely on.

## What is observable

Two things, because neither alone is enough.

**The AHB clock gate**, read out of the clock controller —
`SYSCON->AHBCLKCTRL1[26..28]` / `AHBCLKCTRL2[21..22]` on MCXN, `MRCC_GLB_CCn` on
MCXA. Never out of a CTIMER register: a CTIMER register only answers while the block
is clocked, and whether it is clocked is the question. Gating that clock is the whole
of what `SUSPEND` does for power — from the counter API a stopped counter and a
suspended one are indistinguishable.

**The register image of an armed alarm** — `MR[0]` and its `MCR` interrupt enable.
This is what tells a restored CTIMER from one that came back from reset, and it has to
be the run-time image rather than the devicetree one: on every board here `prescale`,
`mode` and `input` are all `0`, which is also what a reset leaves.
`src/test_control.c` asserts that the armed image is non-zero.

On top of both, every layer asserts behaviour and not only registers: that the counter
advances, and that the alarm the consumer armed still fires. A CTIMER's functional
clock is selected by the *board*, not by this driver, so a register image that came
back perfectly while the clock mux did not would read as restored and still not count.

## Which action brings the block up

`TURN_ON` rebuilds the register block and `RESUME` restarts the counter, and
`test_device_turn_on_rebuilds_the_register_block` asserts that split rather than
assuming it. `TURN_ON` borrows the function clock to write those registers and gates
it again before returning, which is the part that matters here:
`pm_device_driver_init()` runs `TURN_ON` and then stops short of `RESUME` when runtime
PM is about to own the device, so a driver that left the block clocked would boot it
running while the core records it as `SUSPENDED`. `test_runtime_boots_without_a_consumer`
is the check that it does not happen here.

## The policy constraint

A running counter is stopped by any state that stops its clock, and it has no
completion event that could bound a shorter window. The constraint is therefore held
for as long as the counter is running and the device is active: `counter_start()` and
`counter_stop()` take and release it, a suspend releases it, and a resume takes it
again for a counter that was left running. Without the release on suspend, one
`counter_start()` would block Deep Sleep for the rest of the run even with no consumer
holding a reference. `src/test_system.c` asserts both directions.

Which states to declare depends on the clock the board attached to the counter. Every
SoC dtsi behind the targets in `platform_allow` declares the conservative list, for
every instance; `constraints.overlay` restates it for the `system` layer so that layer
does not depend on those dtsi commits being in the tree. Per MCX Nx4x RM Rev. 6_RC2
Table 336 CTIMER0 is "LP/Static" in Deep Sleep and Power Down, so what stops the
counter there is the clock: every board here attaches a PLL that does not survive
those states.

## Test reporting stack

With immediate logging, ztest can resume the console UART and its power domain
while formatting a result on the main thread. On FRDM-MCXA344 and FRDM-MCXA366,
GDB confirmed that this exhausted the default 1 KiB main stack; the truncated
UART output showed up as a timeout. The test uses a 2 KiB main stack to retain
both immediate logging and runtime PM. The ztest worker stack is unchanged.

## Latest hardware results

[Dapeng job 2403632](https://dapeng.nxp.com/app/request/2403632/testcases/) used
Zephyr `f285ae545bc1` and test harness `cabd4661d06b`. All 66 configurations
built; 60 passed on hardware with matching compiled and captured RunIDs.
FRDM-MCXA346's six runs were blocked before flashing because the station's
serial port was unavailable. QSPI variants were not tested.

| Target | `baseline` | `device` | `runtime` | `system` | `sysmanaged` | `dpd` |
| --- | --- | --- | --- | --- | --- | --- |
| `frdm_mcxa153` | pass | pass | pass | pass | pass | pass |
| `frdm_mcxa156` | pass | pass | pass | pass | pass | pass |
| `frdm_mcxa266` | pass | pass | pass | pass | pass | pass |
| `frdm_mcxa344` | pass | pass | pass | pass | pass | pass |
| `frdm_mcxa346` | blocked | blocked | blocked | blocked | blocked | blocked |
| `frdm_mcxa366` | pass | pass | pass | pass | pass | pass |
| `frdm_mcxa577` | pass | pass | pass | pass | pass | pass |
| `frdm_mcxn236` | pass | pass | pass | pass | pass | pass |
| `frdm_mcxn947/mcxn947/cpu0` | pass | pass | pass | pass | pass | pass |
| `mcx_n5xx_evk/mcxn547/cpu0` | pass | pass | pass | pass | pass | pass |
| `mcx_n9xx_evk/mcxn947/cpu0` | pass | pass | pass | pass | pass | pass |

See [ctimer.json](../../results/ctimer.json) for the machine-readable record
and [findings.md](../../docs/findings.md) for known defects.
