# 05 — Schematic Review: CAN, I2C Multiplexer, Isens, and Vsens

**Date:** November 10, 2026
**Method:** netlist exported with `kicad-cli` from `Controller-Board.kicad_sch`, compared against the datasheets in `Datasheets/`. Schematic ↔ PCB parity verified with `kicad-cli pcb drc --schematic-parity`: no differences in real components, 0 unconnected items.

> Paper review. Functional tests remain for after SW2 removal (see "Firmware Tests" at the end).

## Summary

| Block | Part | Verdict |
|---|---|---|
| CAN | U7 SN65HVD230 | OK — Should work |
| External I2C multiplexer | U4 TCA9548A | Warning — **SDA/SCL swapped on all 4 connectors** + no pull-ups on channels |
| Isens (motor current) | U12 ACS725LLCTR-10AU | OK — Should work |
| Vsens (battery voltage) | U11 INA226 | Fail — **Same I2C address (0x40) as PCA9685** -> **Resolved** Nov 10, 2026: PCA9685 moved to 0x41 ([06](06_i2c_ina226_pca9685_rework.md)) |

---

## CAN — U7 SN65HVD230

| Pin | Net | Review |
|---|---|---|
| 1 D | `/CAN_TX` -> IO6 (U2.6) | OK |
| 4 R | `/CAN_RX` -> IO7 (U2.7) | OK |
| 3 VCC | +3V3 | OK (3.3 V part) |
| 2 GND | GND | OK |
| 7 CANH / 6 CANL | J2.1 / J2.2, R15 = 120 Ω between them | OK — bus termination |
| 8 Rs | R16 = 1 kΩ to GND | OK — high-speed mode (datasheet: Rs to GND; 10–100 kΩ = slope control; high = standby) |
| 5 Vref | unconnected | OK — optional |

ESP32-S3 TWAI can be mapped to any GPIO, so IO6/IO7 work fine.

**Notes (do not prevent operation):**
- **J2 has no GND pin** (2-pin JST ZH, only CANH/CANL). Bus nodes need a common ground reference via another path (e.g., power cable), or common-mode voltage will drift outside the transceiver range (−2 to 7 V).
- **Fixed 120 Ω R15:** this board must sit at one end of the bus.
- **U7 had no dedicated decoupling capacitor** in the Rev A schematic (nearest +3V3 cap was C2 ~8.5 mm away; fixed in Rev B).

---

## External I2C Multiplexer — U4 TCA9548A

Master side is correct:

| Pin | Net | Review |
|---|---|---|
| 22 SCL | `/EXT_I2C_SCL` -> IO38, R7 10 kΩ to +3V3 | OK |
| 23 SDA | `/EXT_I2C_SDA` -> IO39, R8 10 kΩ to +3V3 | OK |
| 3 RESET | `/EXT_I2C_RST` -> IO40 | OK (see note) |
| 1, 2, 21 A0–A2 | GND | OK — address **0x70** |
| 24 VCC / 12 GND | +3V3 / GND | OK |

### SDA and SCL Swapped on All Channels

Per the datasheet (Table 4-1), **SDn = data** and **SCn = clock**. The net labels in Rev A were reversed:

| Channel | U4 Pin | Actual Function | Net Label | Connector Pin |
|---|---|---|---|---|
| 0 | 4 SD0 | **data** | `I2C_SCL_CH0` | J14.4 |
| 0 | 5 SC0 | **clock** | `I2C_SDA_CH0` | J14.3 |
| 1 | 6 SD1 / 7 SC1 | data / clock | `SCL_CH1` / `SDA_CH1` | J15.4 / J15.3 |
| 2 | 8 SD2 / 9 SC2 | data / clock | `SCL_CH2` / `SDA_CH2` | J16.4 / J16.3 |
| 3 | 10 SD3 / 11 SC3 | data / clock | `SCL_CH3` / `SDA_CH3` | J17.4 / J17.3 |

**Actual J14–J17 pinout on Rev A:**

| Pin | J14, J15 | J16, J17 |
|---|---|---|
| 1 | GND | GND |
| 2 | **5 V** | **3.3 V** |
| 3 | **SCL** (even though net says SDA) | **SCL** |
| 4 | **SDA** (even though net says SCL) | **SDA** |

**On the Rev A board:** fix in the cable harness by swapping wires 3 and 4 relative to the schematic. **Rev B:** fix the labels (done).

### Missing Channel Pull-ups

The datasheet requires pull-ups on each SDn/SCn. Rev A has none. The TCA9548A is a pass-transistor switch: with VCC = 3.3 V, master-side pull-ups (R7/R8) only pull the channel up to ~VCC − Vth (~2 V), below the VIH of a 3.3 V device.

- Works if **each connected module has its own pull-ups** (most Adafruit/SparkFun breakouts do). On J14/J15, module pull-ups can go to 5 V: the TCA9548A is 5 V-tolerant on channels and performs level translation.
- With a bare sensor without pull-ups, that channel will not work.
- **Rev B:** 4.7–10 kΩ pull-ups per channel, tied to each connector's supply rail (done).

**Notes:**
- RESET (active low) had no pull-up. While IO40 is unconfigured, the mux is in an undefined state. Firmware must drive IO40 high at boot. Rev B: 10 kΩ pull-up (done).
- Channels 4–7 are not brought out to connectors (CH4 had dangling labels in Rev A; cleaned up with no-connects in Rev B).
- U4 had no dedicated decoupling capacitor in Rev A (fixed in Rev B).

---

## Isens — U12 ACS725LLCTR-10AU

Measures motor current: enters via J20 (XT60, `VM` net) and exits as `VMout` to the DRV8874 drivers (U5, U6) and their bulk capacitors.

| Pin | Net | Review |
|---|---|---|
| 1, 2 IP+ | `VM` (J20.2) | OK |
| 3, 4 IP− | `VMout` -> U5.11, U6.11 | OK — correct direction for unidirectional version |
| 8 VCC | +3V3, C16 0.1 µF (~4.7 mm) | OK — ACS725 is 3.0–3.6 V |
| 6 FILTER | C17 = 1 nF to GND | OK |
| 7 VIOUT | `/SensCurrent_IN` -> IO9 (U2.17) | OK — IO9 = ADC1_CH8, works with Wi-Fi active |
| 5 GND | GND | OK |

**Conversion (datasheet, VCC = 3.3 V):**

| Current | VIOUT |
|---|---|
| 0 A | 0.1 × VCC = **0.33 V** |
| 10 A | 0.33 + 10 × 0.264 = **2.97 V** |

I = (V_IO9 − V_zero) / 0.264 V/A. Output is ratiometric: measure V_zero at boot with motors stopped. Use 11/12 dB ADC attenuation. 2.97 V is near the upper limit of the S3 ADC, where linearity degrades.

**Notes:**
- Only sees DC motor current. Servos are powered from `5V_SERVOS` (U8 buck from `VBUS`) and do not pass through U12.
- Unidirectional: regenerative braking (reverse) current is not measured; output saturates near ~0 A.

---

## Vsens — U11 INA226 (Resolved via Rework)

| Pin | Net | Review |
|---|---|---|
| 8 VBUS | `VBUS` (J19.2, 2S–6S battery) | OK — 25.2 V max for 6S < 36 V INA226 rating |
| 10 IN+ / 9 IN− | **both tied to `VBUS`** | Note — no shunt: voltage measurement only (current and power always 0). Matches `Voltage_Sensor` sheet |
| 6 VS | +3V3, C14 0.1 µF | OK |
| 4 SDA / 5 SCL | `/OB_I2C_SDA` (IO18) / `/OB_I2C_SCL` (IO17), R3/R2 10 kΩ | OK |
| 2 A0 / 1 A1 | GND / GND | Address 0x40 (see below) |
| 3 ALERT | unconnected | OK |

### Address Conflict with PCA9685

| Device on `OB_I2C` | Address Pins | Address |
|---|---|---|
| U11 INA226 | A1 = GND, A0 = GND | **0x40** (datasheet, Table 6-2) |
| U9 PCA9685 | A0–A5 = GND | **0x40** |
| U1 BNO085 (Adafruit) | — | 0x4A |
| U9 PCA9685 LED All Call | enabled at power-on | 0x70 |

Both INA226 and PCA9685 respond at 0x40: reads collide on the bus and writes to INA226 also hit PCA9685 registers (and vice versa). **Neither Vsens nor servos work like this.**

> **Resolved on board (Nov 10, 2026):** PCA9685 A0 (U9 pin 1) lifted and jumpered to VDD (pin 28) -> PCA9685 at **0x41**. `perif_test`: scan `0x40 0x41 0x70`, INA226 ID `0x5449`, PCA9685 MODE1 `0x11`. See [06](06_i2c_ina226_pca9685_rework.md). Fixed in Rev B schematic.

**Rework on Rev A board (change one of the two addresses):**

| Option | Action | New Address | Difficulty |
|---|---|---|---|
| **A (recommended)** | U9 PCA9685 (TSSOP-28, 0.65 mm): lift pin 1 (A0) and jumper to pin 28 (VDD, same end of package, opposite side) | PCA9685 -> **0x41** | Medium |
| B | U11 INA226 (TSSOP-10, 0.5 mm): lift pin 2 (A0) and jumper to pin 4 (SDA) or pin 5 (SCL), same side | INA226 -> **0x42** / **0x43** | Hard (fine pitch) |

**Rev B:** tie INA226 A0 to VS (0x41) or PCA9685 A0 to VDD (0x41) (done).

---

## Firmware Tests (after SW2 removal)

| Block | Test | Expected |
|---|---|---|
| OB_I2C (IO17/IO18) | I2C scan | 0x4A (BNO085), 0x70 (PCA9685 All Call), and 0x40 shared. After rework: 0x40 and 0x41 separately |
| EXT_I2C (IO38/IO39) | IO40 high, scan | 0x70 (TCA9548A). Write `0x01` and read back `0x01` |
| Mux channels | Module with pull-ups on J14–J17 (with 3<->4 swapped cable on Rev A) | Appears when its channel is selected |
| Isens | ADC on IO9 with no load | ~0.33 V |
| Vsens | INA226 bus voltage register (1.25 mV/LSB) | Battery voltage on J19 |
| CAN | TWAI in `NO_ACK` / self-test mode on IO6/IO7 | Transmits without bus errors; with a second node, exchanges frames |
