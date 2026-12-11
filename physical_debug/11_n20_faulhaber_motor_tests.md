# 11 — Motor Tests: N20 and Faulhaber at 12 V

**Date:** November 20, 2026
**Objective:** First use of the test bench ([10](10_motor_bench.md)) with real motors: document current-vs-duty curves for an N20 and a Faulhaber motor, free-running and locked-rotor, and test both channels simultaneously.

**Data:** [`motor_tests/2026-11-20/`](motor_tests/2026-11-20/) (CSVs, panel screenshots, plots, and full table).

## Summary

| # | Result |
|---|---|
| R1 | OK — The bench worked under real load: 4 complete or near-complete sweeps on M2, STOP latched HALT, and no reboots occurred during sequences |
| R2 | OK — **N20 free:** `I_supply` proportional to duty, `I_motor` ≈ **0.17 A** constant and forward/reverse asymmetry ≤ 4 %. Textbook behavior; also validates the ACS725 measurement chain |
| R3 | WARN — **Faulhaber free:** curve is non-monotonic. Rises to **0.257 A at 60 %** and drops to **0.110 A at 100 %**. At partial duty the motor draws more than at full voltage. Hypothesis: low-inductance coreless rotor + 20 kHz PWM with brake (slow decay) forced by PMODE = GND. Confirm by repeating at 50 kHz |
| R4 | WARN — **Faulhaber locked:** up to **1.37 A** sustained at 100 % and 10 ms peaks of **2.28 A**, but with high scatter and differences between runs and directions. The lock appears non-rigid. Run (a) was cut off mid-way through −100 % |
| R5 | OK — **Both channels at 100 % (manual):** **4.246 A** peak on VM (10 ms average) without `ilim` HALT, stopped via STOP |
| R6 | OK — The **power board (Board 2, functional LM5175)** supplied 12 V VM during the test, with its input swept live from 8 to 24 V |
| — | WARN — P3/P4 from [07](07_power_review.md) remain open: no electrical failure at these currents, but **temperature was not measured** and steps lasted ≤ 2 s |

## Setup

| Item | Value |
|---|---|
| Control board | Rev A with `controller_board_motor_bench` (boot #687 in N20 capture) |
| Logic | Via USB. J19 unpowered: Vbus (INA226) = 0.00 V in all logs |
| VM (J20) | **12 V from LM5175 power board (Board 2)**. Its input was swept live from 8 to 24 V during the test. VM is not measured on the control board: 12 V is the setpoint |
| Channel | **M2 (U6 -> J4)** in all four sweeps. M1 only in the manual dual-channel test |
| Settings | Ramp 200 %/s, `ilim` 2.0 A (100 ms average), PWM 20 kHz, ACS725 zero 320 mV |
| Sequence | `sweep` M2, 20 -> 100 % in 20 % steps, forward and reverse, settle 1 s + measure 1 s (~23 s per run) |
| Motor 1 | N20 with gearbox (exact part number unavailable) |
| Motor 2 | Faulhaber, referred to by team as M124 (exact part number unavailable) |
| Shaft lock | *Pending: how shaft was locked (by hand, vise, etc.)* |

## Files

| Repo File | Downloaded As | Test | Rows |
|---|---|---|---|
| [`data/N20_free_sweep_M2.csv`](motor_tests/2026-11-20/data/N20_free_sweep_M2.csv) | `controller_board_motor_log_N20.csv` | N20 no load | 221 |
| [`data/FM_free_sweep_M2.csv`](motor_tests/2026-11-20/data/FM_free_sweep_M2.csv) | `controller_board_motor_log_FM.csv` | Faulhaber no load | 220 |
| [`data/FM_locked_sweep_M2_a.csv`](motor_tests/2026-11-20/data/FM_locked_sweep_M2_a.csv) | `controller_board_motor_log_FM_Stall.csv` | Faulhaber locked, 1st attempt (aborted) | 214 |
| [`data/FM_locked_sweep_M2_b.csv`](motor_tests/2026-11-20/data/FM_locked_sweep_M2_b.csv) | `controller_board_motor_FM_Stall_1.csv` | Faulhaber locked, 2nd attempt | 223 |
| [`img/panel_sweep_N20.png`](motor_tests/2026-11-20/img/panel_sweep_N20.png) | capture 16:43 | Panel showing N20 sweep report | — |
| [`img/panel_dual_channel_peak.png`](motor_tests/2026-11-20/img/panel_dual_channel_peak.png) | `max_I_ControllerBoard.png` | Panel after manual dual-channel test | — |
| [`plots/`](motor_tests/2026-11-20/plots/) | — | Curves, time series, and [`summary.md`](motor_tests/2026-11-20/plots/summary.md) (per-step table) | — |

Order (a) -> (b) comes from download timestamps (16:54 and 16:58).

CSV columns: `t_s` (since sequence start), `step` and `label`, `duty1`/`duty2` (%), `isens_a` (100 ms mean), `isens_max_a`/`isens_min_a` (max and min of 10 ms means since last peak reset; sequence resets them at the start of each measurement window), `vbus_v`.

## Results

![VM current vs duty](motor_tests/2026-11-20/plots/current_duty_curves.png)

![Time series](motor_tests/2026-11-20/plots/time_series.png)

Steady-state VM supply current: mean of the last second of each step, in A. The table with standard deviation, peaks, and estimated `I_motor` is in [`plots/summary.md`](motor_tests/2026-11-20/plots/summary.md).

| duty | N20 + | N20 − | FM free + | FM free − | FM locked (a) + | FM locked (a) − | FM locked (b) + | FM locked (b) − |
|---|---|---|---|---|---|---|---|---|
| 20 % | 0.035 | 0.037 | 0.135 | 0.135 | 0.266 | 0.206 | 0.251 | 0.281 |
| 40 % | 0.068 | 0.066 | 0.231 | 0.234 | 0.370 | 0.421 | 0.420 | 0.518 |
| 60 % | 0.098 | 0.100 | **0.257** | 0.251 | 0.428 | 0.693 | 0.623 | 0.877 |
| 80 % | 0.133 | 0.132 | 0.195 | 0.196 | 0.565 | 0.832 | 0.640 | 0.835 |
| 100 % | 0.174 | 0.167 | **0.110** | 0.109 | 0.625 | 1.208 WARN | **1.373** | 0.955 |

WARN Step cut short: the sequence ended before the end of that window (see R4).

## Analysis

### R2 — N20 free: clean reference

- `I_supply` grows linearly with duty (0.035 -> 0.174 A). `I_supply / duty` gives **`I_motor` ≈ 0.164–0.184 A across all steps**. This is textbook behavior for a no-load motor whose current is set by friction, with continuous current within the PWM cycle (large `L/R` compared to the 50 µs period).
- Forward and reverse match: max asymmetry 4 % (panel reported 2 PASS, 0 WARN).
- **This also validates the measurement.** The ACS725 reads point samples of the PWM waveform and firmware spreads the phase with a random delay. If the phase locked, `I_supply / duty` would not come out constant.
- The panel table ([capture](motor_tests/2026-11-20/img/panel_sweep_N20.png)) and the table computed from CSV with `plot_runs.py` agree within ±0.001 A.

### R3 — Faulhaber free: higher draw at partial duty

- At no load, at 100 % (no switching), the Faulhaber draws **0.110 A**: that is its true no-load current at 12 V.
- At partial duty it draws **more**: 0.135 A at 20 %, 0.231 A at 40 %, and a peak of **0.257 A at 60 %**. Both directions match within ±0.006 A, so it is repeatable and not noise. Within-window standard deviation is low (≤ 0.013 A).
- A no-load motor with continuous current would behave like the N20: `I_supply ∝ duty`. Here, at 20 % `I_supply / duty` gives 0.67 A, 6× the no-load current. **The `I_motor` estimate does not apply to this motor.**

**Hypothesis.** Faulhaber DC micromotors have a coreless rotor (self-supporting winding) with much lower terminal inductance than an iron-core motor like the N20. On the DRV8874 with PMODE = GND (PH/EN mode, fixed in Rev A), PWM off-time is always **low-side brake** (slow decay). With short `L/R` compared to the 50 µs period:

1. During on-time, current rises nearly to `(V − E)/R`.
2. During off-time, the bridge shorts the motor: back-EMF reverses the current and **brakes** on every cycle.
3. To maintain speed, the motor draws extra current during on-time.

The result is ripple current dissipated as `I²R` in the winding with no useful work. At 100 % there is no switching and the effect disappears. At 20 % average voltage and back-EMF are low, so the effect is also smaller. Thus the peak occurs at intermediate duty.

**Consequences:**
- Extra motor heating at partial speed: a coreless rotor has low thermal tolerance.
- Higher current in VM and traces.
- Lower efficiency right in a robot's normal operating range.

**How to confirm** (already supported by the bench):
1. Repeat the free sweep with `freq 50000`: if it is ripple, the 60 % peak should drop significantly. Optionally also test `freq 10000`: it should rise.
2. Measure terminal inductance (LCR) or read it from the exact part's datasheet.

**Options if confirmed:**
- Higher PWM frequency (bench supports up to 50 kHz; DRV8874 supports 100 kHz).
- Series inductor with the motor.
- **Rev B:** leave PMODE configurable (optional resistor or GPIO) to allow PWM mode with fast decay or coast.

### R4 — Faulhaber locked

| Observation | Value |
|---|---|
| Sustained current at 100 % | (a) 0.625 A forward / 1.208 A reverse (aborted); (b) **1.373 A** forward / 0.955 A reverse |
| Scatter within 1 s window | ±0.03 to ±0.34 A (vs ≤ ±0.017 A in free-running tests) |
| 10 ms peaks | Up to **2.135 A** (a) and **2.280 A** (b) |
| Time series | (a) rises slowly within each step (from 1.0 to 1.55 A at −100 %); (b) jumps between 0.5 and 2.1 A |

A rigidly locked shaft has zero back-EMF. Current would be steady and proportional to duty, equal in both directions and across runs. The measured current is unstable, differs by direction, and differs between (a) and (b). This points to a **non-rigid lock**: the shaft slips or was held by hand, and partial back-EMF alters the current.

Therefore, the stall curve **is not motor data** but reflects how it was held. What it does show:
- True stall current at 12 V is **≥ 1.37 A**, so total resistance (winding + 2 × Rds(on) + leads) is **≤ ~8.8 Ω**. Compare with datasheet terminal resistance.
- If the winding measures < ~3.9 Ω, a true stall at 12 V would exceed ITRIP (3.06 A) and the DRV8874 would chop-regulate it.
- With `ilim` at 2.0 A over 100 ms, a rigid stall at 100 % may or may not trip HALT depending on resistance. Adjust `ilim` for the test.

**Aborted run (a):** the CSV ends at 21.9 s with duty still at −100 % and without the ramp-down rows. The sequence aborted, though the CSV does not store the cause. The `[FAIL] aborted: ...` line is in the report (`/seq.txt`), which was not downloaded. Most likely an `ilim` HALT: current was rising (1.55 A on the last row, 10 ms peak of 2.14 A) and the 100 ms average that trips it is not always captured because the log samples every 100 ms. It could also have been a STOP. *To be confirmed with the team.*

### R5 — Both channels at 100 % from sliders

Manual test, no CSV. From the [capture](motor_tests/2026-11-20/img/panel_dual_channel_peak.png):

- **4.246 A peak** on VM (max of 10 ms averages) and −0.034 A minimum.
- HALT reads **"STOP from panel"**. Firmware preserves the first HALT cause, so **`ilim` did not trip before STOP**: the 100 ms average stayed below 2.0 A even though 10 ms averages reached 4.25 A. The peak was a short transient (startup or reversal).
- 4.246 A exceeds a single driver's ITRIP (3.06 A), so both channels were contributing simultaneously.
- *Not recorded:* load on each motor and which buttons were pressed (startup from 0, ±100 reversal...).

Two observations from the capture to check:
- Top reads **NO RESPONSE**: when captured, the panel had lost connection to the board.
- The sequence box reads **"no sequence"**: this only happens if the board rebooted after the last sequence. If nobody reset it intentionally, check `brownouts` and `reset_reason` in `/status.json`. A motor-noise reboot would be a major finding because logic was powered via USB and VM from a separate supply.

### R6 — Power board as VM supply

The LM5175 power board used was Board 2 (the functional LM5175). It delivered 12 V VM while its input was swept live from 8 to 24 V, according to the team. Load during this test was up to ~1.4 A sustained (2 s), with 10 ms peaks of 4.25 A. Its log is in `Hardware-Potencia/physical_debug/README.md`. *Pending: the input sweep log.*

### Power traces (P3/P4 from 07)

Currents in this test through M2 (U6, 0.35 mm OUT2, ~1.5 A for ΔT = 20 °C per IPC-2221): up to 1.37 A sustained for 2 s and 2.3 A peaks. No failures, but 2 s is too short to heat a trace and **temperature was not measured**. P3/P4 remain open until running `soak` with a thermal camera.

## Pending and Next Tests

1. **Complete motor specs** (setup table): R, L, and no-load current of the Faulhaber, gear ratio of the N20, and note how the shaft was locked. Exact part numbers for both motors are unavailable.
2. **Confirm R3:** free sweep of the Faulhaber at 50 kHz (and at 10 kHz) with the same settings; compare with `plot_runs.py`.
3. **Rigid lock** (vise) at low duty first: `step` or short `soak`, adjusted `ilim`.
4. **On every test, also download the report** (`/seq.txt`): it records the abort cause.
5. **Thermal P3/P4:** `soak` at 1, 2, and 3 A with a thermal camera, on M1 and M2.
6. **Repeat on M1 (U5):** all sweeps today were on M2.
7. Measure VM with a multimeter or from the power board during testing.
8. Clarify the reboot in the dual-channel test (R5).

Possible firmware improvements based on the above:
- Write sequence settings and HALT cause into the CSV header so each CSV is self-contained.
- Store test history in flash with the motor name.

## Regenerating the Plots

```bash
cd Hardware/physical_debug/motor_tests/2026-11-20
python3 ../../controller_board_motor_bench/plot_runs.py \
  "N20 free=data/N20_free_sweep_M2.csv" "Faulhaber free=data/FM_free_sweep_M2.csv" \
  "Faulhaber locked (a)=data/FM_locked_sweep_M2_a.csv" \
  "Faulhaber locked (b)=data/FM_locked_sweep_M2_b.csv" --out plots
```

`plot_runs.py` accepts any panel CSV. Argument order sets the colors. `--window` must match the sequence's "measure" window.
