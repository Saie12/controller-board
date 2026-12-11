# 09 — Full Self-Test over Wi-Fi and USB

**Status:** Flashed on November 10, 2026. **Current image in flash.**

Firmware [`controller_board_selftest/controller_board_selftest.ino`](controller_board_selftest/controller_board_selftest.ino): combines `perif_test` and `wifi_telemetry`. Every 5 s it runs all checks and publishes the same report over Wi-Fi and USB.

## Tests

| Block | Test | Counted in Summary |
|---|---|---|
| Onboard I2C | Scan (expected `0x40 0x41 0x70`) | Info |
| INA226 (0x40) | ID `0x5449` + Vbus | Yes |
| INA226 | Write/readback: rewrites current config value and reads it back | Yes |
| PCA9685 (0x41) | Read MODE1 (`0x11` at power-on) | Yes |
| PCA9685 | Write/readback: `0x5A` to LED0_ON_L, reads back and restores. In SLEEP, no PWM output | Yes |
| PCA9685 All Call (0x70) | Presence | Yes |
| BNO085 | 0x4A/0x4B | `N/A` while `BNO085_MOUNTED = false` |
| TCA9548A (0x70, external bus) | Writes `0x01` to control register and reads back | Yes |
| Channels CH0–CH3 (J14–J17) | Scan of each channel | Info |
| Isens (ACS725, IO9) | VIOUT within 250–450 mV at no load | Yes |
| CAN (IO6/IO7) | Self-reception frame through SN65HVD230 | Yes |

When BNO085 is populated, set `BNO085_MOUNTED = true` and re-flash.

## How to Test

### 1. Over Wi-Fi

1. Connect your PC to **`Controller-Board`**, password **`ctrl1234`** (internet will be unavailable while connected).
2. Open **http://192.168.4.1/**: report refreshing every 2 s, with `[PASS]` in green and `[FAIL]` in red.
3. Optional:
   - **http://192.168.4.1/status.json**: telemetry + `selftest` object with each result (`true`/`false`), `pass`, and `fail`.
   - **http://192.168.4.1/report.txt**: plain-text report.
   - `python3 Hardware/physical_debug/wifi_telemetry/controller_board_monitor.py`: also works with this firmware.
4. Reconnect to your normal Wi-Fi network.

### 2. Over USB

Serial monitor at 115200 on `/dev/serial/by-id/usb-Espressif_USB_JTAG_serial_debug_unit_80:45:6B:52:F6:2C-if00` (Arduino IDE, `pio device monitor`, etc.). Opening the port resets the board (logs `reason USB`); the first report appears after ~5 s.

## Flash Output (over USB)

```
===== Controller-Board selftest #2 | ESP32-S3 rev v0.2 | MAC 80:45:6b:52:f6:2c | uptime 10 s =====
[System] boot #664, reason USB, brownouts 0, 32.4 C, free heap 240804 B
[Wi-Fi] AP Controller-Board, IP 192.168.4.1, clients 0
[Onboard I2C] IO18 SDA / IO17 SCL
  devices: 0x40 0x41 0x70 (expected 0x40 0x41 0x70)
  [PASS] INA226 at 0x40: ID 0x5449 (expected 0x5449) | Vbus = 0.000 V
  [PASS] INA226 config write/read: 0x4127
  [PASS] PCA9685 at 0x41: MODE1 = 0x11 (0x11 at power-on = SLEEP + ALLCALL)
  [PASS] PCA9685 LED0_ON_L write/read: wrote 0x5A, read 0x5A
  [PASS] PCA9685 LED All Call at 0x70
  [N/A ] BNO085 not mounted (nothing responds at 0x4A/0x4B)
[I2C Mux] IO39 SDA / IO38 SCL / IO40 RESET
  [PASS] TCA9548A at 0x70: control wrote 0x01, read 0x01
  [INFO] CH0 J14 (5V) : (none)
  [INFO] CH1 J15 (5V) : (none)
  [INFO] CH2 J16 (3V3): (none)
  [INFO] CH3 J17 (3V3): (none)
[Isens] ACS725 on IO9 (0 A = 0.1 x VCC, 264 mV/A)
  [PASS] VIOUT = 318 mV -> I = -0.001 A (calibrated zero 319 mV, max 0.039 A)
[CAN] SN65HVD230, TX IO6 / RX IO7, 500 kbit/s, NO_ACK + self-reception
  [PASS] echo received | state RUNNING, TEC 0, REC 0, bus errors 0
===== SUMMARY: 8 PASS, 0 FAIL =====
```

Network `Controller-Board` visible from PC (WPA2, channel 1).

## Full Verification (November 10, 2026)

| Interface | Result |
|---|---|
| Wi-Fi (page at 192.168.4.1) | Tested by team |
| USB (serial monitor) | **8 PASS, 0 FAIL** |

During the USB readout, the board was powered **simultaneously via VBUS (bench supply at 8 V) and USB**: INA226 measured **Vbus = 8.002 V**, the first live Vsens reading after the PCA9685 rework. Also confirms VBUS and USB together work without issue (see P9 in [07](07_power_review.md)).

```
[System] boot #666, reason USB, brownouts 0, 35.4 C, free heap 240804 B
  devices: 0x40 0x41 0x70 (expected 0x40 0x41 0x70)
  [PASS] INA226 at 0x40: ID 0x5449 (expected 0x5449) | Vbus = 8.002 V
  ...
  [PASS] VIOUT = 321 mV -> I = 0.013 A (calibrated zero 318 mV, max 0.046 A)
  [PASS] echo received | state RUNNING, TEC 0, REC 0, bus errors 0
===== SUMMARY: 8 PASS, 0 FAIL =====
```

## Flashing

```bash
FQBN="esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,UploadMode=default,FlashMode=qio,FlashSize=4M,PartitionScheme=default,PSRAM=disabled"
arduino-cli compile -b "$FQBN" Hardware/physical_debug/controller_board_selftest
arduino-cli upload  -b "$FQBN" -p /dev/serial/by-id/usb-Espressif_USB_JTAG_serial_debug_unit_80:45:6B:52:F6:2C-if00 Hardware/physical_debug/controller_board_selftest
```
