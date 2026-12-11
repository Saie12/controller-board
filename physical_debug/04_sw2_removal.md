# 04 — SW2 (BOOT) Removal and Verification

**Status:** SW2 desoldered on November 10, 2026. Firmware runs normally.

## Why

SW2 shorts IO0 (U2 pin 27) to GND (see [02_sw1_sw2_errata.md](02_sw1_sw2_errata.md)), forcing the chip to always boot into download mode. It was useful for initial flashing, but while mounted **no firmware can run**.

## Procedure

1. Unplug USB.
2. Desolder SW2, **or** cut two diagonally opposite leads if you want to keep the button.
3. Unpowered: verify **no continuity** between C4 (IO0 side) and GND.
4. Plug in USB.

## Verification Checklist

| # | Test | Expected | Result |
|---|---|---|---|
| 1 | IO0 (C4) when powered | ~3.3 V (internal pull-up) | |
| 2 | `lsusb` | `303a:1001 Espressif USB JTAG/serial debug unit` | |
| 3 | ROM log after reset | `boot:0x8 (SPI_FAST_FLASH_BOOT)` instead of `boot:0x20 (DOWNLOAD…)` | |
| 4 | Serial monitor (Arduino IDE or `pio device monitor`, 115200) | `perif_test` report every 5 s, header `===== Controller-Board perif_test #N \| ESP32-S3 rev v0.2 \| MAC 80:45:6b:52:f6:2c …` | |
| 5 | Flashing without buttons (`pio run -t upload` or Arduino IDE) | esptool enters download mode automatically, `Hash of data verified`, app resumes | |

## Expected Output of `perif_test` (Before INA226/PCA9685 Rework)

| Block | Line | Expected |
|---|---|---|
| Onboard I2C | `devices:` | `0x40 0x4A 0x70` (0x4B instead of 0x4A depending on BNO085) |
| | INA226 | `[FAIL] … ID = 0x1408 …: INA226/PCA9685 collision` → confirms conflict. After rework: `[PASS] INA226 at 0x40 (ID 0x5449) \| Vbus = …` |
| | PCA9685 | `[INFO] Nothing at 0x41`. After rework: `[PASS] PCA9685 at 0x41 \| MODE1 = 0x11` |
| | All Call / BNO085 | `[PASS]` |
| I2C Mux | TCA9548A | `[PASS] … control written 0x01, read 0x01` |
| | CH0–CH3 | `(none)` with no modules connected |
| Isens | VIOUT | `[PASS] VIOUT = ~330 mV -> I = ~0.00 A` at no load |
| CAN | echo | `[PASS] echo received \| state RUNNING, TEC 0 …`. If TEC rises and no echo: check U7, IO6/IO7, or termination R15 |

The value `0x1408` comes from bus-ANDing the INA226 ID (`0x5449`) with the PCA9685 PRE_SCALE register (`0x1E`, repeated because auto-increment is off at power-up). Any value other than `0x5449` indicates a collision or fault.

Vsens only measures if a battery is connected to J19. Isens does not need the motor battery to read zero.

If step 3 still shows `DOWNLOAD`, IO0 is still low: check for solder bridges on the SW2 pads.

---

## Results (November 10, 2026)

### Boot

1. **First power-on after desoldering SW2: booted into download mode** (`boot:0x21 (DOWNLOAD(USB/UART0))`). Readout via esptool (read-only):

   | Register | Value | Interpretation |
   |---|---|---|
   | `GPIO_STRAP_REG` (0x60004038) | `0x21` | bit 3 = 0 → IO0 was low when straps were latched |
   | `GPIO_IN_REG` (0x6000403C) | `0x3c064801` | bit 0 = 1 → IO0 currently high |
   | `IO_MUX_GPIO0_REG` (0x60009004) | `0xb00` | internal pull-up active, input enabled |
   | `RTC_CNTL_OPTION1_REG` (0x6000812C) | `0x0` | no USB force-download |

   USB-Serial/JTAG resets (RTS, `--after hard-reset`) **do not re-latch straps**: it stayed in download mode. A watchdog reset re-latches them and the app booted:

   ```bash
   esptool --port <port> --before no-reset --after watchdog-reset chip-id
   ```

2. **USB replug: booted normally** and `perif_test` ran from `#0`. The previous download-mode boot did not recur.

   It was suspected that C4 (100 nF on IO0, charging through the ~45 kΩ internal pull-up, τ ≈ 4.5 ms) was slower than EN (R1 10 kΩ × C3 100 nF, τ = 1 ms). **Unconfirmed**: on a clean power-on it boots reliably. If it recurs on normal replug, the first test is removing C4.

### `perif_test`

| Block | Result |
|---|---|
| Onboard I2C: scan | `0x40 0x70` |
| INA226 | `ID = 0x1408` (expected `0x5449`) → **PCA9685 collision confirmed**. Raw Vbus `0x0000`. **Resolved** after rework in [06](06_i2c_ina226_pca9685_rework.md): ID `0x5449` |
| PCA9685 at 0x41 | Nothing (before rework). **After rework:** present, MODE1 `0x11` |
| PCA9685 All Call 0x70 | OK |
| BNO085 0x4A/0x4B | No response: **module not mounted yet** |
| TCA9548A | OK at 0x70, control `0x01` written and read |
| Channels CH0–CH3 | `(none)`, no modules connected |
| Isens | OK, VIOUT = 316–319 mV → −0.04 to −0.05 A (ADC offset) |
| CAN | OK, echo received, `RUNNING`, TEC 0, REC 0, 0 bus errors |

On the PC, after the watchdog reset the port returned as `/dev/ttyACM1`. Use the stable path:

```
/dev/serial/by-id/usb-Espressif_USB_JTAG_serial_debug_unit_80:45:6B:52:F6:2C-if00
```
