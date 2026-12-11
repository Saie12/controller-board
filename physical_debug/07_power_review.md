# 07 — Power Review: VBUS, 5 V Buck, 3V3, and VM

**Date:** November 10, 2026
**Method:** netlist from `Controller-Board.kicad_sch` + PCB geometry (traces, filled zones, vias) + full DRC, against the datasheets in `Datasheets/` (TPS54331, AMS1117, DRV8874, INA226, ACS725).

## Architecture

```
J19 XT60 (VBUS, 2S–6S) ──┬── U11 INA226 (Vbus)
                         └── U8 TPS54331 buck ── L1 15 µH ── 5V_SERVOS ──┬── J6–J10 servos
                                                                         └── D3 SS54 ─┐
J1 USB-C (5VUSB) ── D2 SS54 ──────────────────────────────────────────────────────────┴── /5V ──┬── J14/J15 (5 V I2C)
                                                                                                └── U3 AMS1117 ── +3V3
J20 XT60 (VM) ── U12 ACS725 (Isens) ── VMout ──┬── U5 DRV8874 ── J3
                                               └── U6 DRV8874 ── J4
```

## Summary

| # | Severity | Finding |
|---|---|---|
| P1 | Before testing | **Voltage rating of capacitors on VBUS/VM unconfirmed.** In the Rev A BOM, Cin1 shares a line with C2/C5 (3.3/5 V rails) and Chf1 with C_5 (soft-start). If the same part was populated, it may be rated 10–16 V |
| P2 | Before testing | **VBUS only has ceramic caps (10 µF + 10 nF + 0.1 µF).** Hot-plugging a 4S–6S battery can produce an overshoot spike up to ~2× Vbat, exceeding the 30 V absolute max of TPS54331 (100 µF 50 V bulk C19 added in Rev B) |
| P3 | High | U5/U6 VM pins **outside the VMout zone**: fed by 0.45/0.40 mm traces (~7 mm). At ITRIP ≈ 3.1 A per driver they heat up |
| P4 | High | Motor OUT2 traces at 0.45 mm (U5, ~10 mm) and 0.35 mm (U6, ~3.6 mm). OUT1 at 1.5 mm |
| P5 | High | Servos and logic share the buck (limit ≥ 3.5 A). A stalled servo can pull down 5V_SERVOS -> /5V -> ESP32 brownout |
| P6 | Medium | TPS54331 EN at ~4.5 V with full 6S (abs max 5 V); reaches 5 V at VBUS ≈ 27.9 V |
| P7 | Medium | On USB only, AMS1117 headroom is tight (~1.1–1.2 V during Wi-Fi peaks) |
| P8 | Medium | L1 inductor and bulk capacitors lacked part numbers in Rev A: verify L1 Isat ≥ ~4 A |
| — | OK | Output divider, UVLO, soft-start, compensation, freewheeling diode, 5 V diode ORing, DRC clean of power errors |

---

## Buck U8 TPS54331 (VBUS -> 5V_SERVOS)

| Parameter | Components | Calculation | Verdict |
|---|---|---|---|
| Input range | — | 3.5–28 V operating, **30 V abs max**. Full 6S = 25.2 V | OK — 2.8 V margin to operating max |
| Output voltage | R_5 10.2 k / R_6 1.91 k | 0.8 × (1 + 10.2/1.91) = **5.07 V** (4.89–5.25 V across Vref tolerance) | OK |
| EN UVLO | R_1 200 k / R_2 42.2 k | Starts **6.97 V**, stops **6.37 V** (up to 7.55/6.95 V at 1.35 V max EN) | OK — cuts off 2S at ~3.2 V/cell |
| EN at full 6S | — | 25.2 × 42.2/242.2 + 4 µA × 34.9 k ≈ **4.53 V** | Medium — 5 V limit at VBUS ≈ 27.9 V (P6) |
| Soft-start | C_5 10 nF | 10 nF × 0.8 V / 2 µA = **4 ms** | OK (1–10 ms recommended) |
| Bootstrap | C_4 0.1 µF | — | OK |
| L1 ripple | L1 15 µH, 570 kHz | 0.47 A p-p at 25.2 V, 0.34 A at 12 V | OK |
| Max duty cycle | 90 % min | Drops out of regulation below ~6.6 V at 3 A (nearly empty 2S): output drops to ~0.9 × Vin | Acceptable — UVLO cuts off shortly after |
| Min on-time | 160 ns max | At 25.2 V: D/fsw ≈ 390 ns | OK |
| Compensation | R_3 16.2 k, C_6 1.8 nF, C_7 120 pF | Crossover ≈ 10 kHz (44 µF nominal), zero 5.5 kHz, pole 82 kHz | OK — reasonable |
| Freewheeling diode | D_2 B340 (40 V / 3 A) | Avg current at 6S and 3 A ≈ 2.3 A -> ~1.2 W in SMC | OK (gets warm at full load) |
| Current limit | internal | **≥ 3.5 A** | See P5 and P8 |
| Input capacitor | Cin1 10 µF 1206 + Chf1 10 nF | Voltage rating unconfirmed on Rev A | P1 |
| Output capacitor | Cout1 + Cout2 22 µF 1206 | — | OK |

### Buck Layout (Rev A)

| Loop / Trace | Measurement | Verdict |
|---|---|---|
| VIN (U8.2) <-> Chf1 | 2.8 mm | OK |
| VIN (U8.2) <-> Cin1 | 5.7 mm | Acceptable |
| U8 GND <-> Cin1 GND | 11.1 mm (via plane) | Hot loop somewhat large |
| PH <-> D_2 / L1 | 6.3 / 7.3 mm, copper zone on F.Cu | OK |
| PH pads in zone | Thermal relief with 0.5 mm spokes | Works; solid connection preferred in Rev B |
| VBUS trace | 0.7 mm × 40 mm + 1.5 mm × 22 mm, 35 µm | OK (~2.5 A for ΔT = 20 °C; buck input at 2S full load ≈ 2.4 A) |
| Feedback divider | 5V_SERVOS sense ~20 mm from Cout1; VSENSE 7–8 mm from R_5/R_6 | OK |

## 5 V and 3.3 V Rails

| Node | Estimated Value | Verdict |
|---|---|---|
| 5V_SERVOS | 5.07 V | OK — 2 mm traces, F.Cu and In2 zones, 18 vias |
| /5V from battery | 5.07 − ~0.4 V (D3) ≈ **4.65 V** | OK |
| /5V from USB | 5.0 − drop on 5VUSB traces (0.2–0.3 mm) − ~0.4 V (D2) ≈ **4.5 V** | Marginal |
| AMS1117 (max dropout 1.3 V at 0.8 A) | Headroom ~1.35 V on battery, ~1.2 V on USB only | P7: USB-only with full-power Wi-Fi is tight |
| AMS1117 dissipation | (4.65 − 3.3) × 0.3 A ≈ 0.4 W | OK — SOT-223 |
| +3V3 | Plane on In2.Cu (15 µm) + traces | OK |
| D4 SMBJ5.0A on 5VUSB | TVS | OK |

## Motors: VM -> ACS725 -> DRV8874

| Parameter | Value | Verdict |
|---|---|---|
| ACS725 (U12) | 10 A, VM/VMout zones with solid connections to IP+/IP− | OK |
| DRV8874 ITRIP | VREF 3.3 V / (R9 or R14 = 2.4 kΩ × 450 µA/A) ≈ **3.06 A** (IMODE to GND: fixed off-time) | — |
| U5 VM feed (Rev A) | U5.11 -> 0.45 mm × ~7 mm trace -> C9 -> zone | P3: ~1.8 A for ΔT = 20 °C (IPC-2221); at 3 A, ~60 °C |
| U6 VM feed (Rev A) | U6.11 -> 0.40 mm × ~7 mm trace -> C12 -> zone | P3 |
| OUT1 (U5, U6) | 1.5 mm | OK |
| U5 OUT2 (Rev A) | 0.45 mm × ~10 mm | P4 |
| U6 OUT2 (Rev A) | 0.35 mm × 3.6 mm, then 1.5 mm | P4 (~1.5 A for ΔT = 20 °C) |
| VM decoupling | C9/C12 0.1 µF at 6.5 mm, 100 µF bulk at 9–10 mm | OK (C9/C12/bulk voltage rating: see P1) |
| Charge pump | C8/C10 22 nF CPH–CPL (must withstand VM), C7/C11 220 nF VCP–VM | Verify voltage rating of C8/C10 |
| nSLEEP | IO14/IO11 with 10 k pull-up -> driver awake at power-on | OK |

## Input Protections

| Input | Reverse Polarity | Fuse | Hot-Plug Spikes |
|---|---|---|---|
| J19 VBUS | Keyed XT60 (cannot reverse) | None | Ceramic only in Rev A (P2; C19 bulk added in Rev B) |
| J20 VM | Keyed XT60 | None | 2 × 100 µF bulk (damped) |
| J1 USB | — | None | D4 TVS |

## DRC (Rev A Baseline)

No power errors. 4 `hole_clearance` errors on the USB-C footprint (J1, between its own pads and NPTH holes), silkscreen warnings, and a harmless 3.85 mm dangling trace on `5V_SERVOS` (B.Cu). 0 unconnected items.

---

## VBUS Test Result (November 10, 2026)

| Test | Result |
|---|---|
| VBUS 8 to 22 V from bench supply | Stable across full range |
| 8 V with supply current limit ≥ 300 mA (including Wi-Fi AP mode) | Stable |
| 8 V with supply current limit < 300 mA | Repeated brownouts: Wi-Fi TX peaks exceed limit. **Use ≥ 300 mA limit at 8 V** (higher VBUS draws proportionally less input current) |

Finding status after test:

| # | Status |
|---|---|
| P1 | Board operated up to 22 V, but voltage ratings of Cin1, Chf1, C15, C9, C12, C8, C10, and bulk caps **remain unconfirmed on Rev A**. Confirm before 6S (25.2 V) |
| P2 | Open on Rev A: do not hot-plug 4S+ batteries without bulk capacitance on J19 |
| P3, P4 | Open on Rev A. First loaded test ([11](11_n20_faulhaber_motor_tests.md), Nov 20): M2 up to 1.37 A sustained for 2 s and 4.25 A peak (10 ms) with both channels, no failures. **Temperature still needs measurement** with `soak` |
| P5 | Open: pending loaded servo test |
| P6, P7, P8 | Open |

### P9 — 5VUSB Reads ~2 V When Powered Only via VBUS

**Observation (Nov 10, 2026):** with the board powered via J19 and **no USB connected**, the 5VUSB pad on D4 measures ~2 V on a multimeter.

**What is on `/5VUSB`:** only J1 (VBUS A4/A9/B4/B9), D2 anode (SS54), and D4 cathode (SMBJ5.0A) to GND. No other path. PCB orientation is correct: D2 pad 1 (K) = `/5V`, pad 2 (A) = `/5VUSB`; D4 pad 1 (K) = `/5VUSB`, pad 2 (A) = GND.

**Explanation:** with VBUS present, `/5V` ≈ 4.65 V sits at D2's cathode, so D2 is reverse-biased. A Schottky diode has noticeable reverse leakage (µA at room temperature, rising sharply with temperature). With USB unplugged, 5VUSB floats between D2's leakage (toward `/5V`) and D4's leakage (toward GND), and a ~10 MΩ multimeter reads the midpoint. This is a **µA** source, not a rail capable of sourcing current. If D2 were mounted backward, 5VUSB would read ~4.2–4.3 V stiffly, not ~2 V.

**Effect when plugging in a PC:**
- PC on: its VBUS (5 V nominal) exceeds `/5V` from the buck minus diode drop; D2 conducts or stays near zero bias. No current flows into the PC beyond leakage.
- PC off or unpowered host: µA leakage cannot lift the host's VBUS (loaded by its capacitors and circuitry); it stays at ~0 V.
- D3 blocks USB from back-powering `5V_SERVOS` (servos never draw power from the PC).

**Proposed check:**
1. With VBUS applied and USB unplugged, place a 10 kΩ resistor from 5VUSB (D4) to GND: voltage should drop to a few mV.
2. Or measure current from 5VUSB to GND: should read µA.

**Status:** **Verified harmless (Nov 10, 2026):** with 10 kΩ from 5VUSB to GND, voltage drops to ~0 mV. It is purely leakage; using VBUS and USB simultaneously is safe. **Rev B (optional):** 100 kΩ bleed resistor from 5VUSB to GND so the pad does not float, or an ideal-diode MOSFET instead of D2.

---

## Recommended Power Test Plan

0. **Before applying more than ~10 V:** confirm voltage ratings of Cin1, Chf1, C15 (VBUS), C9, C12, C8, C10, and bulk caps C10_Bulk1/2 (VM). For 6S: ≥ 35 V, preferably 50 V.
1. **Bench supply on J19, 200–300 mA limit, no USB, no loads:**
   - Ramp up to 8 V: buck should turn on near **6.97 V**. Measure 5V_SERVOS ≈ 5.07 V, /5V ≈ 4.6–4.7 V, +3V3.
   - Ramp down slowly: should shut off near **6.37 V**.
   - Step up to max battery voltage (≤ 25.2 V) while monitoring U8 temperature.
2. **Battery:** at 4S or higher, **do not hot-plug** directly into J19 on Rev A while only ceramic caps are fitted. Use a bench supply, an anti-spark switch, or tack a ≥ 35 V 47–220 µF electrolytic across J19 for testing.
3. **Load on 5V_SERVOS:** resistor or electronic load at 0.5 -> 1 -> 2 -> 3 A. Watch U8, D_2, L1, and telemetry (reboots and brownouts).
4. **VM:** current-limited bench supply, unloaded motors first. Check temperature of U5/U6 VM and OUT2 traces at 1, 2, and 3 A with a thermal camera.
5. Throughout testing: run `controller_board_monitor.py` ([08_wifi_telemetry.md](08_wifi_telemetry.md)) and **disconnect USB** when testing real battery resilience (with USB plugged in, D2 holds up `/5V` and masks brownouts).
