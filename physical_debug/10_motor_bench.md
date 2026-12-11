# 10 — Motor Test Bench (U5/U6 DRV8874)

**Date:** November 20, 2026
**Objective:** Load-test both H-bridges and close open findings P3/P4 from [07](07_power_review.md) (thin VM and OUT2 traces on U5/U6).

**Files:** [`controller_board_motor_bench/`](controller_board_motor_bench/): PlatformIO firmware (`src/main.cpp`). Everything is operated from the board's web panel: manual control, STOP, and test sequences.

## Hardware as Built in Rev A

From the `Controller-Board.kicad_sch` netlist and the DRV8874 datasheet:

| Signal | M1 (U5 -> J3) | M2 (U6 -> J4) | Note |
|---|---|---|---|
| EN/IN1 | IO16 | IO12 | PWM (LEDC, 20 kHz default, 10-bit) |
| PH/IN2 | IO15 | IO13 | Direction: high = forward (OUT1 -> OUT2) |
| nSLEEP | IO14 | IO11 | 10 k pull-up (R11/R13). In the schematic the net is named `DRVx_PMode`, but it goes to nSLEEP |
| PMODE | GND | GND | **Fixed PH/EN mode.** EN = 0 is brake (both low-side); "coast" is only achieved with nSLEEP = 0 |
| IMODE | GND | GND | Fixed off-time (25 µs) and **automatic OCP retry** (2 ms): no latched faults to clear |
| VREF / IPROPI | 3.3 V / 2.4 kΩ | 3.3 V / 2.4 kΩ | ITRIP ≈ 3.3 / (2.4 k × 450 µA/A) ≈ **3.06 A** per driver |
| nFAULT | only R10 to 3V3 | only R12 to 3V3 | **Does not reach ESP32** (fixed in Rev B schematic) |
| IPROPI | only R9 to GND | only R14 to GND | **Does not reach ESP32** (fixed in Rev B schematic) |

Testing consequences:

- **No per-channel current or fault notification.** The only measurement is total VM current with the ACS725 (IO9). To measure how much each motor draws, test them one at a time (which the sequences do).
- A driver OCP or TSD is only observable as a current drop or a motor stopping.
- **VM is not measured on the board.** The INA226 measures VBUS (J19). If VM (J20) comes from another supply, record its voltage manually.
- At power-up, the nSLEEP pull-up wakes the drivers before firmware runs; EN stays low via its internal pull-down (brake), so the motors do not spin. Firmware drives nSLEEP low on the first line of `setup()`.

**For Rev B:** route nFAULT to a GPIO (an open-drain pin can be shared between both drivers) and IPROPI to two ADC1 pins. IO1–IO5, IO8, and IO10 (ADC1) are available.

## What the Bench Measures

The measured current is **supply current**, not motor current. In PH/EN mode, during the PWM off-time the motor current recirculates through the low-side FETs and does not pass through the ACS725:

```
I_supply ≈ duty × I_motor        ->        I_motor ≈ I_supply / duty
```

The sequence report shows the `I_motor` estimate only for duty >= 20 %. The OUT1/OUT2 traces carry `I_motor`; the VM trace carries pulses of `I_motor` (RMS ≈ `I_motor × √duty`).

VIOUT has no RC filter and the ADC takes point samples, so each reading lands at an arbitrary PWM phase. The firmware takes 4 readings per ms with a random 0–50 µs delay between them so they do not lock to the PWM phase:

| Value | Meaning |
|---|---|
| `isens_a` | 100 ms mean (400 samples). This is what triggers `ilim` |
| `isens_max_a` / `isens_min_a` | Max and min of 10 ms averages since the last `peaks`. A spike shorter than 10 ms is averaged out |
| Negative | The motor feeds energy back into VM (regenerative braking or reversal). The ACS725 is unidirectional, but can read down to ≈ −1.2 A |

## Firmware `controller_board_motor_bench`

### Web Panel

Connect to AP `Controller-Board` (password `ctrl1234`) and open `http://192.168.4.1/`. Top to bottom:

| Section | Contents |
|---|---|
| **STOP** | Red button; also spacebar (outside text fields) |
| **HALT** | Appears when a HALT is active, with the cause and **Release** button |
| Telemetry | Mean, peak, and min I, Vbus (J19), ACS725 zero, last event, and last command response |
| **Test Sequence** | Test, parameters, and **Start Sequence** button. Below: progress, PASS/WARN/FAIL report, and CSV download link |
| Manual Control | One slider per motor (−100 to 100 %), fixed duty buttons, brake and coast, settings (ramp, ilim, deadman, PWM), zero, and peak reset |

During a sequence or HALT, manual control and the sequence form are disabled.

### STOP and HALT

**STOP halts everything and leaves the board in HALT.** STOP sets both motors to coast (nSLEEP = 0), aborts any running sequence (marked FAIL in the report), and **rejects all motion commands** (`m`, `brake`, sliders, start sequence) until **Release** (`release`) is pressed. During HALT, non-motion commands remain available: `coast`, settings, `zero`, `peaks`, `status`.

Three conditions trigger the same latched HALT, with its cause shown in the panel:

| Cause | When |
|---|---|
| STOP | Button, spacebar, or `stop` over USB |
| Overcurrent | `isens_a` (100 ms mean) > `ilim`. The ACS725 task drives nSLEEP low directly without waiting for `loop()` |
| Deadman | A motor is active and nothing polled `/status.json` or sent commands within `deadman` ms (default 2000). Triggers if the panel is closed or Wi-Fi drops |

Other protections:

- **On boot**, both drivers sleep and there is no HALT.
- **Hardware ITRIP (3.06 A)** remains active even if `ilim` is raised.

### Test Sequences

**Started only from the panel button.** Over USB, `run` is rejected. They run in an onboard task, so they do not depend on the PC beyond keeping the panel open (the panel feeds the deadman). While a sequence is running, only STOP is accepted.

| Test | What it does | What it flags |
|---|---|---|
| `sweep` | Duty from *step* to *max* in both directions on the selected channel; settles *settle* s and measures *measure* s | WARN if at max duty current is < 30 mA (motor disconnected, no VM, or not switching) or if forward/reverse asymmetry exceeds 25 % |
| `step` | Unramped step from brake for *time* (2 s default) | Startup peak (10 ms mean) vs steady-state |
| `reverse` | *cycles* reversals at ±*duty*, *time* per direction, using active ramp | WARN if negative current > 0.1 A (regeneration into VM) |
| `soak` | Continuous run at *duty* for *time* (60 s default, max 600); reports every 5 s | Current drift. Temperature is measured separately |
| `both` | Each motor alone and then both together at *duty* | WARN if "both" differs > 25 % from the sum |
| `zero` | Calibrates ACS725 zero | — |
| `full` | `zero` + `sweep`, `step`, and `reverse` on M1 and M2 + `both` (~1.5 min with defaults) | — |

Blank *ramp* and *ilim* use the board defaults; if filled in, they apply only during the sequence. A HALT or error aborts the sequence and counts as FAIL.

**Logging:** the board saves one row every 100 ms (time, step, M1 and M2 duty, mean/peak/min I, Vbus) up to 4000 rows (~400 s). **Download CSV** (`/log.csv`) is enabled when the sequence finishes; downloading pauses `loop()` while transferring. The text report is at `/seq.txt`.

### Commands

Over USB (115200) or `http://192.168.4.1/cmd?c=<command>`. The panel uses the same commands.

| Command | Effect |
|---|---|
| `m <1\|2\|all> <duty>` | Duty from −100 to 100 %. Wakes driver and follows ramp |
| `brake <channel>` | Immediate duty 0 with EN = 0 (brake) |
| `coast <channel>` | nSLEEP = 0: bridge coast, no HALT |
| `stop` / `release` | HALT (see above) / clear it |
| `ramp <%/s>` | Duty ramp rate (default 200 %/s; 0 = step). When reversing, ramps down to 0 first |
| `ilim <A>` | HALT on 100 ms mean current (default **2.0 A**, 0.1 to 9 A) |
| `deadman <ms>` | Default 2000 ms; 0 = off. Over USB, use `deadman 0` to send manual commands without tripping |
| `freq <Hz>` | PWM frequency, 1 to 50 kHz |
| `zero` | Calibrates ACS725 zero (both motors coasting). Runs automatically on boot |
| `peaks`, `status`, `ping`, `help` | Reset peaks, JSON status, keep deadman alive, help |
| `run <test> [key=value ...]` | Panel only |

`/status.json` keeps the `wifi_telemetry` fields, so `controller_board_monitor.py` also logs Vbus, Isens, reboots, and brownouts while the bench is running.

Flashing: `pio run -t upload` in `controller_board_motor_bench/` (replaces `controller_board_selftest`; to switch back, flash that sketch). When opening the serial port with pyserial, set `dtr = rts = False` before `open()`; otherwise the chip may remain in `waiting for download`.

## Recommended Procedure

0. **Before exceeding ~10 V on VM:** confirm voltage ratings of C9, C12, C8, C10, and VM bulk caps (07, P1).
1. **Bench supply on J20 at 12 V, 1 A limit**, J19 powered (or USB), motors **with no mechanical load**.
2. Connect to AP and open `http://192.168.4.1/`. Jog each motor manually at ±25 %: verify direction and that "coast"/"brake" behave differently.
3. Test STOP: with a motor spinning, press STOP (and spacebar). Confirm it coasts, panel shows HALT, and controls remain locked until **Release**.
4. In the panel, select `full` sequence -> **Start Sequence**. When done, download the CSV and copy the summary into the table below.
5. **Thermal load (P3/P4):** with mechanical load or locked rotor, raise supply limit and run `soak` at 1, 2, and 3 A `I_motor`, one motor at a time, with *ilim* above expected `I_supply`. Measure U5/U6, the VM trace (U5.11/U6.11, 0.45/0.40 mm), and OUT2 (U5 0.45 mm, U6 0.35 mm) with a thermal camera or thermocouple. With a locked rotor at 100 %, the driver regulates at ITRIP ≈ 3.06 A via chopping, so `I_supply` reads below `I_motor`.
6. `both` at the highest load supported in step 5.

## Results

| Date | VM | Motor / Load | Test | Result |
|---|---|---|---|---|
| 2026-11-20 | 12 V (power board, Board 2) | N20 free, M2 | `sweep` 20–100 % | OK — `I_motor` ≈ 0.17 A constant, asymmetry ≤ 4 % ([11](11_n20_faulhaber_motor_tests.md)) |
| 2026-11-20 | 12 V (power board, Board 2) | Faulhaber free, M2 | `sweep` 20–100 % | WARN — Max 0.257 A at 60 %, 0.110 A at 100 %: non-monotonic curve, likely PWM ripple ([11](11_n20_faulhaber_motor_tests.md), R3) |
| 2026-11-20 | 12 V (power board, Board 2) | Faulhaber locked, M2 (2 runs) | `sweep` 20–100 % | WARN — Up to 1.37 A sustained and 2.28 A peak; non-rigid lock; 1st run cut short ([11](11_n20_faulhaber_motor_tests.md), R4) |
| 2026-11-20 | 12 V (power board, Board 2) | Faulhaber on M1 and M2 | Manual, both at 100 % | OK — 4.246 A peak (10 ms) without `ilim` HALT ([11](11_n20_faulhaber_motor_tests.md), R5) |

Plots and tables from panel CSVs: `controller_board_motor_bench/plot_runs.py` (see [11](11_n20_faulhaber_motor_tests.md#regenerating-the-plots)).
