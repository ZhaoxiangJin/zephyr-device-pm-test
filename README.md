# zephyr-device-pm-test

Out-of-tree test harness for **Zephyr device power management** on NXP MCUs.

Many NXP drivers in Zephyr either do not implement device PM, or implement it but have never been
exercised, so it is unknown whether the PM hooks work. This harness builds one focused test per
driver, drives it through six increasingly demanding PM layers, and reports per layer whether each
transition behaves. A failing layer is a finding, not a broken harness.

This repository tests device PM, not general driver API conformance. Normal API calls
establish and observe a working peripheral. Invalid-argument, invalid-channel,
repeated-setup and post-disable API error-code tests are out of scope; PM state,
runtime ownership and observable hardware behavior remain in scope.

| Case | IP | Driver under test |
| --- | --- | --- |
| [tests/ctimer](tests/ctimer) | CTIMER ([latest result](results/ctimer.json)) | `drivers/counter/counter_mcux_ctimer.c` |
| [tests/freqme](tests/freqme) | FREQME ([latest result](results/freqme.json)) | `drivers/clock_monitor/clock_monitor_nxp_freqme.c` |
| [tests/ftm](tests/ftm) | FTM ([latest result](results/ftm.json)) | `drivers/pwm/pwm_mcux_ftm.c` |
| [tests/lpadc](tests/lpadc) | LPADC ([latest result](results/lpadc.json)) | `drivers/adc/adc_mcux_lpadc.c` |
| [tests/lpcmp](tests/lpcmp) | LPCMP (no result recorded) | `drivers/comparator/comparator_nxp_lpcmp.c` |
| [tests/lpdac](tests/lpdac) | LPDAC ([latest result](results/lpdac.json)) | `drivers/dac/dac_mcux_lpdac.c` |
| [tests/lpuart](tests/lpuart) | LPUART ([latest result](results/lpuart.json)) | `drivers/serial/uart_mcux_lpuart.c` |
| [tests/mrt](tests/mrt) | MRT ([latest result](results/mrt.json)) | `drivers/counter/counter_nxp_mrt.c` |
| [tests/port](tests/port) | PORT pin-mux ([latest result](results/port.json)) | `drivers/pinctrl/pinctrl_nxp_port.c` |
| [tests/sctimer](tests/sctimer) | SCTimer ([latest result](results/sctimer.json)) | `drivers/pwm/pwm_mcux_sctimer.c` |
| [tests/vref](tests/vref) | VREF ([latest result](results/vref.json)) | `drivers/regulator/regulator_nxp_vref.c` |
| [tests/wwdt](tests/wwdt) | WWDT ([latest result](results/wwdt.json)) | `drivers/watchdog/wdt_mcux_wwdt.c` |

What it has found so far: [docs/findings.md](docs/findings.md).

## Prerequisites

A **freestanding Zephyr application and Zephyr module**. It does not vendor Zephyr; inside an
existing west workspace it builds against that workspace's Zephyr, and each test pulls this
repository in as a module itself, so `west build` needs no extra flag. The optional
[west manifest](west.yml) pins the integrated Zephyr baseline and its modules for a standalone
CI workspace.

- A Zephyr revision with the driver and PM prerequisites of the selected case;
  see its README and the tested revisions in `results/`.
- The NXP HAL module (`hal_nxp`) from the Zephyr manifest.
- A working Zephyr build environment (`west`, Zephyr SDK).

Clone it *inside* your west workspace, next to `zephyr/`:

```
zephyrproject/
  zephyr/
  zephyr-device-pm-test/   <-- here
```

For a separate CI workspace, use this repository as the manifest source:

```sh
west init -m https://github.com/ZhaoxiangJin/zephyr-device-pm-test --mr <test-commit> pm-ci
cd pm-ci
west update
```

This checks out the pinned Zephyr at `zephyr/` and this test module at
`zephyr-device-pm-test/`. The same test directories and layer snippets apply.
Using this entry point does not require adding or publishing a Zephyr submanifest.

Hardware runners must initialize this manifest as a west workspace before using
Zephyr extension commands. A plain Git checkout of this repository is not a
substitute: scanner/build support alone does not establish hardware-run support.

`west twister` needs one thing that `west build` does not. Twister decides whether a scenario's
`required_snippets` exist *before* it configures anything, so it never sees the module this
repository's `CMakeLists.txt` adds, and every layer scenario would be filtered out as
`Snippet pm-* not found`. Point it at the repository once per shell:

```sh
export ZEPHYR_EXTRA_MODULES=/c/repos/workspace/zephyrproject/zephyr-device-pm-test
```

## Running

```sh
BOARD=frdm_mcxn947/mcxn947/cpu0

# One layer, one board.
west build -b $BOARD zephyr-device-pm-test/tests/lpadc -p always -S pm-runtime
west flash

# Every layer, every board the cases declare.
west twister -T zephyr-device-pm-test/tests -O /c/tw --all --ninja --short-build-path
```

`-S <snippet>` selects the layer; omit it for `baseline`. The `system` layer's state list is
per peripheral and comes from driver DTS constraints or the case's own overlay. If the case
provides `constraints.overlay`, add `-- '-DEXTRA_DTC_OVERLAY_FILE=constraints.overlay'` for a
manual build; Twister configures this per case. The layers, and what each one proves, are in
[docs/pm-layers.md](docs/pm-layers.md). On Windows both a short `-O` and
`--short-build-path` are required — [docs/boards.md](docs/boards.md#windows-outdir) says why.
Quote the whole CMake argument on PowerShell to keep the overlay filename intact.

Tests are ztest suites, so twister reports per check rather than per image, and "not observable on
this SoC" is a skip rather than a silent pass.

## Layout

```
tests/<ip>/          one case per driver: layers as files, wiring as overlays
snippets/pm-*/       the layer definitions - the only place a layer is configured
lib/pm_test/         forced low-power transition, console revival, layer assertions
include/pm_test/
docs/                see below
results/             one latest result per driver: <case>.json
scripts/             collect_results.py
```

## Documentation

| | |
| --- | --- |
| [docs/pm-layers.md](docs/pm-layers.md) | **normative**: the six layers, what each proves, how to run one |
| [docs/findings.md](docs/findings.md) | every defect found, with status — one read for "what is still open" |
| [docs/boards.md](docs/boards.md) | supported board targets, what is out of scope, the Windows outdir trap |
| [docs/authoring-a-case.md](docs/authoring-a-case.md) | how to add a driver case |
| [docs/results.md](docs/results.md) | the result-record schema and how to produce one |
| [docs/zephyr-pm-notes.md](docs/zephyr-pm-notes.md) | Zephyr PM configuration requirements |

## Why the results are in the repository

The [Device PM report](https://zhaoxiangjin.github.io/zephyr-data/reports/device-pm/) derives device
PM *enablement* by statically analysing the Zephyr tree, but no amount of source analysis can say
whether a transition was ever exercised. That evidence only exists here, so it is recorded in a form
a tool can read: `case.yaml` ties a case to the compatibles it covers, `testcase.yaml` declares the
board targets and the layers, and `results/<case>.json` records each driver's latest result.
