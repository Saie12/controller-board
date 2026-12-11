# 06 — Rework: INA226 / PCA9685 I2C Address Collision at 0x40

**Status:** Resolved on November 10, 2026 (Option A: PCA9685 -> 0x41). See [Result](#result).
**Problem:** U11 (INA226) and U9 (PCA9685) both respond at 0x40 on `OB_I2C` (see [05_can_i2c_sensors_review.md](05_can_i2c_sensors_review.md)). Confirmed on the board with `perif_test`: INA226 ID reads `0x1408` instead of `0x5449`.

## Solution: Move PCA9685 to 0x41

PCA9685 address = `1 A5 A4 A3 A2 A1 A0`. Tying **A0 (pin 1) to VDD** sets it to `1000001` = **0x41**. INA226 stays at 0x40.

### Why U9 instead of U11

| | U9 PCA9685 (TSSOP-28) | U11 INA226 (TSSOP-10) |
|---|---|---|
| Pitch | 0.65 mm | 0.5 mm |
| Pin to lift | 1 (A0), at the corner | 2 (A0), between two other pins |
| Jumper target | Pin 28 (+3V3), same end, opposite side (5.7 mm) | Pin 4 (SDA) or 5 (SCL), same side, jumping over pin 3 |
| Final address | PCA9685 -> 0x41 | INA226 -> 0x42 / 0x43 |

**Cannot cut trace on U9:** on `F.Cu`, pads 1, 3, and 4 are joined by a 1.5 mm GND trace (wider than the pads) and pad 2 goes to the plane. A0–A3 form a single copper block to GND, so **lifting the pin is required**.

### Can another address pin be used?

Electrically yes: any of A0–A5 to VDD gives a free address on `OB_I2C`. Occupied: INA226 0x40, All Call 0x70, BNO085 0x4A/0x4B (when mounted). Sub Call addresses (0x71/0x72/0x74) are disabled at power-on.

| Pin to VDD | Pin # | PCA9685 Address | Copper on Rev A Board |
|---|---|---|---|
| **A0** | **1** | **0x41** | Under 1.5 mm GND trace. **Corner pin, VDD (pin 28) directly across** |
| A1 | 2 | 0x42 | Under 1.5 mm GND trace, between two GND pads |
| A2 | 3 | 0x44 | Under 1.5 mm GND trace, between two GND pads |
| A3 | 4 | 0x48 | Under 1.5 mm GND trace, between two GND pads |
| A4 | 5 | 0x50 | Rounded end of 1.5 mm trace overlaps pad 5, plus a 0.15 mm trace to VSS (pin 14) running **under the package** |
| A5 | 24 | 0x60 | Tied to OE (23) and EXTCLK (25), both GND, via 0.15/0.3 mm traces in 0.25 mm gaps. Impractical to cut; wire to VDD would cross EXTCLK, SCL, and SDA |

All options require lifting a pin. A0 is the easiest.

### Location (top view, Rev A PCB coordinates)

U9 at (42.28, 92.76) mm, rotated 90°, on the top side:

```
          28   27   26   25   24  ...  15
         +3V3 SDA  SCL       GND
          ▄    ▄    ▄    ▄    ▄         ▄        <- top row, y = 89.90
        ┌──────────────────────────────────┐
     ┌──┤ ●                                │
 wire   │             U9 PCA9685           │
     └──┤                                  │
        └──────────────────────────────────┘
          ▀    ▀    ▀    ▀    ▀         ▀        <- bottom row, y = 95.62
          1    2    3    4    5   ...  14
          A0   A1   A2   A3   A4
          ^
     lift this pin
```

| Pad | Net | Position (mm) |
|---|---|---|
| 1 (A0) | GND -> **lift** | (38.05, 95.62) |
| 28 (VDD) | +3V3 | (38.05, 89.90) |
| 27 (SDA) | `/OB_I2C_SDA` | (38.70, 89.90), **0.65 mm from pin 28: do not touch** |

### Procedure

1. Unplug USB and any battery.
2. Identify U9 pin 1 by the package dot: corner of the pin 1–14 row.
3. Apply flux to pin 1. Heat the pin and lift the lead with a fine needle or scalpel about 0.3–0.5 mm until it clears the pad.
4. Place a small piece of Kapton tape over pad 1 (or bend the lead cleanly upward) so it cannot re-contact GND.
5. Solder a fine wire (30 AWG kynar or magnet wire) to the lifted lead.
6. Route the wire **around the outside** of the left end of the package to pin 28 and solder it to the **outer tip of pad 28**, away from pin 27. Alternative: scrape solder mask from the 0.5 mm +3V3 trace exiting pin 28 to the left.
7. Clean flux.

### Unpowered Verification

| Measurement | Expected |
|---|---|
| U9 pin 1 <-> GND | **Open** |
| U9 pin 1 <-> +3V3 (pin 28 or C2) | **Short** |
| Pin 27 (SDA) <-> pin 28 | Open (no solder bridge) |
| Pin 1 <-> pin 2 | Open |

### Verification with `perif_test` (no re-flash needed)

| Line | Expected |
|---|---|
| `devices:` | `0x40 0x41 0x70` |
| INA226 | `[PASS] INA226 at 0x40 (ID 0x5449) \| Vbus = …` (with battery on J19; without battery Vbus ≈ 0 V) |
| PCA9685 | `[PASS] PCA9685 at 0x41 \| MODE1 = 0x11` |

### Firmware

Initialize PCA9685 at **0x41**, e.g. `Adafruit_PWMServoDriver pwm(0x41);`. INA226 stays at 0x40.

## Alternative: Move INA226 (Harder)

Lift U11 pin 2 (A0, pad at (92.50, 54.20)) and jumper to pin 4 (SDA) -> **0x42**, or pin 5 (SCL) -> **0x43** (INA226 datasheet, Table 6-2). The wire crosses over pin 3 (ALERT, unconnected) at 0.5 mm pitch.

## Result

Rework completed (U9 pin 1 -> pin 28). Verified with `perif_test` over USB:

```
[Onboard I2C] IO18 SDA / IO17 SCL
  devices: 0x40 0x41 0x70
  [PASS] INA226 at 0x40 (ID 0x5449) | Vbus = 0.000 V
  [PASS] PCA9685 at 0x41 | MODE1 = 0x11 (0x11 at power-on)
  [PASS] PCA9685 LED All Call at 0x70
```

Vbus = 0 V because no battery was connected to J19. `wifi_telemetry` also reported `ina226_ok: true` and `pca9685_at_0x41: true`.

**Incident during rework:** between 16:29 and 16:31 USB failed with `error -71` (`device descriptor read/64`, `device not accepting address`, `unable to enumerate`), and the one successful connection dropped after 10 s. It cleared on the board before verification; root cause unidentified. From 16:35 onward it enumerates cleanly.

## Rev B

In the schematic: INA226 A0 to VS (0x41), or PCA9685 A0 to VDD (0x41). Only one of the two (PCA9685 A0 -> +3V3 applied in Rev B).
