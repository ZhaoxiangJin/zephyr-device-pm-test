# WWDT

MCXN/MCXA `nxp,lpc-wwdt` through `drivers/watchdog/wdt_mcux_wwdt.c`.
The hardware assertions observe `wwdt0`; MCXA577 also instantiates `wwdt1` for
multi-instance build coverage. This is not WWDT1 hardware coverage.

## Lifetime and observable state

The watchdog starts once per image, in `WDT_FLAG_RESET_NONE` mode with a 10 s
timeout. All idle tests run in suite setup before that start.
Setup must acquire the driver's runtime reference without a consumer get.
The shared running session uses options=0. Watchdog API conformance, invalid
calls, repeated setup and post-disable error codes are outside this case's scope.
Normal install/setup/feed calls establish the PM test's hardware preconditions.

Idle device suspend gates register access. A running watchdog is busy,
rejects device suspend and continues counting.

- Read the bus gate from SYSCON/MRCC, not from an unclocked WWDT.
- Compare `MOD`, `TC`, `WINDOW` and `WARNINT` with status flags masked out.
- Observe `TV` decreasing and a legal feed reloading it.
- Rejected suspend leaves the register clock on, the configuration unchanged,
  and the countdown running without a reload.
- Terminal disable halts the divider and releases the driver's runtime reference
  and constraints. PM transitions must leave the watchdog stopped.
- The system layer checks the generated, enabled disabling states against policy
  locks. A property with no generated states cannot pass.

## Expected per layer

| Layer | Evidence |
| --- | --- |
| `baseline` | supported setup/feed work; no PM assumed |
| `device` | idle clock gating; running suspend is rejected without interrupting the countdown; disabled resume stays stopped |
| `runtime` | boot is inactive; setup acquires usage 1; extra consumer get/put leaves it active; feed preserves usage; disable releases the driver reference |
| `system` | exact constraints and driver reference survive balanced extra consumer get/put; disable releases them |
| `sysmanaged` | idle Deep Sleep retains configuration; ordinary Sleep skips the busy watchdog and the countdown advances; after disable Deep Sleep stays stopped |
| `dpd` | idle DPD clears a TC sentinel while RAM configuration survives; running policy excludes DPD; after disable DPD clears WDEN and leaves the watchdog stopped |

The running low-power test forces only ordinary Sleep, and observes PM entry
notifications. It does not force DS/PD/DPD around policy locks. A passing idle DPD
round trip is not evidence of continuous watchdog supervision during DPD.
The session's constraints remain held until successful hardware disable.
The terminal suite runs explicitly after the running suite. It observes a quiet
interval of twice the timeout after the disabled watchdog's PM round trip;
the baseline observes the same interval without PM. The low-power layers
repeat the interval after their deeper post-disable transition. Disabled MMIO
uses a new observation reference.

The framework suite runner selects the running and terminal stages through
predicates, retaining suite execution statistics and the final run-all check.
Each running test confirms its feed reloaded TV before continuing. Reload
observation is bounded to 2 ms, and countdown samples allow the preceding reload
to settle before comparing TV. A nondecreasing sample reports both TV values,
elapsed time, gate, HALT and MOD. Setup reports pre-start, install
and start boundaries so an incomplete boot can be located without treating it
as a watchdog verdict.

## Scope and execution

`testcase.yaml` lists the MCXN/MCXA targets. The case does not configure SCG or
low-power clock sources and does not relax the SoC's restrictions in an overlay.
There is no `constraints.overlay`: the driver DTS changes are prerequisites.

The counter and its feed-window position are not claimed to survive power loss.
The timeout callback must not fire during this run. Register-only assertions do
not prove oscillator accuracy or real watchdog reset behavior; use separate,
controlled reset tests for early-feed and timeout behavior.

Use a fresh boot for each new session. Disable does not make this driver's
watchdog restartable. Consumers must never put the driver's session reference;
asynchronous suspend and warning/callback delivery are not qualified here.
Separate reset-enabled tests are required to check actual watchdog reset behavior;
this interrupt-only harness is not a substitute for those checks.

## Latest hardware result

The [2026-12-25 result](../../results/wwdt.json) records 66 build-and-run passes:
all six layers on 11 physical MCXN/MCXA boards, using one internal-flash variant
per board. The tested driver is `4b015238ae1`, the CI revision with the test import
is `f240c3456d2e`, and the harness revision is `c68df3024ed2`.

All 66 final Twister reports matched the compiled RunIDs and UART source and
layer markers. The coverage limits above still apply: these are interrupt-only
checks of `wwdt0`, not reset-enabled or WWDT1 hardware tests.
