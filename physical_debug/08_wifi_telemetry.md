# 08 — Wi-Fi Telemetry for Power Testing

**Status:** Used during the November 10, 2026 VBUS test (AP mode). Replaced afterward by `perif_test` to verify the PCA9685 rework; re-flash this sketch for upcoming power tests.

**Reading after power test:** `boot_count` = 662, `brownouts` = 0. Drops with the supply limited to < 300 mA did not show up as `BROWNOUT`: the rail collapsed completely and the chip cold-booted (power-on reset), bypassing the brownout detector. For future tests, watch `boot_count` and `reboot` events in the CSV, not just `brownouts`.

## What It Does

Firmware [`wifi_telemetry/wifi_telemetry.ino`](wifi_telemetry/wifi_telemetry.ino):

| Field | Source | Notes |
|---|---|---|
| `uptime_ms`, `boot_count`, `reset_reason`, `brownouts` | `esp_reset_reason()` + NVS counter | Counter survives power loss: shows total reboots and brownouts after a test |
| `vbus_v`, `vbus_min_v`, `vbus_max_v` | INA226, bus register (1.25 mV/LSB) | `null` while `ina226_ok` is `false` (unresolved PCA9685 address collision) |
| `isens_mv`, `isens_a`, `isens_max_a` | ACS725 on IO9, 16 samples every 100 ms | Zero calibrated at boot (`isens_zero_mv`) with motors stopped |
| `pca9685_at_0x41` | I2C scan | `true` after the rework in [06](06_i2c_ina226_pca9685_rework.md) |
| `chip_temp_c`, `free_heap`, `min_free_heap` | ESP32-S3 | |
| `wifi_mode`, `ip`, `rssi_dbm`, `ap_clients` | Wi-Fi | |

All I2C reads are read-only.

**Endpoints:**

| URL | Content |
|---|---|
| `http://192.168.4.1/` | Auto-refreshing status page (1 s) |
| `http://192.168.4.1/status.json` | JSON with the fields above |
| `http://192.168.4.1/reset_max` | Resets `isens_max_a`, `vbus_min_v`, and `vbus_max_v` |

Also prints the same JSON over USB every second.

## Wi-Fi

- **Default (AP):** the board creates network **`Controller-Board`**, password **`ctrl1234`**, IP **192.168.4.1**. Connect your PC to this network.
- **Existing network (STA):** compile with
  ```bash
  --build-property 'compiler.cpp.extra_flags=-DCTRL_WIFI_SSID="MySSID" -DCTRL_WIFI_PASS="password"'
  ```
  (Use `compiler.cpp.extra_flags`, not `build.extra_flags`: the latter overrides the board's USB mode defines.)
  Reachable as `controller-board.local` (mDNS) or by the IP printed in the USB JSON. Falls back to AP mode if it fails to connect within 15 s.

## PC Monitor

[`wifi_telemetry/controller_board_monitor.py`](wifi_telemetry/controller_board_monitor.py), Python standard library only:

```bash
python3 Hardware/physical_debug/wifi_telemetry/controller_board_monitor.py                               # AP mode
python3 Hardware/physical_debug/wifi_telemetry/controller_board_monitor.py --host controller-board.local # STA mode
python3 Hardware/physical_debug/wifi_telemetry/controller_board_monitor.py --interval 0.2 --csv test_6S.csv
```

- One line per sample: timestamp, uptime, Vbus, Vbus min, Isens, Isens max, temperature, RSSI, boots, and reset reason.
- `*** OFFLINE` when the board stops responding and `*** BACK ONLINE after N s` when it returns.
- `*** REBOOT #n: … reason BROWNOUT …` when `boot_count` increments or uptime drops.
- Everything is logged to CSV (`controller_board_power_<date>.csv` by default), with `event` = `offline` / `online` / `reboot`.

Tested against a mock server (drop + `BROWNOUT` reboot): detects both events.

## Flashing

```bash
FQBN="esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,UploadMode=default,FlashMode=qio,FlashSize=4M,PartitionScheme=default,PSRAM=disabled"
arduino-cli compile -b "$FQBN" Hardware/physical_debug/wifi_telemetry
arduino-cli upload  -b "$FQBN" -p /dev/serial/by-id/usb-Espressif_USB_JTAG_serial_debug_unit_80:45:6B:52:F6:2C-if00 Hardware/physical_debug/wifi_telemetry
```

Replaces `perif_test`. To return to peripheral testing, re-flash `perif_test`.

**No need to jumper IO0 to flash:** esptool enters download mode automatically over USB-Serial/JTAG. If IO0 is tied to GND at the final reset, the chip stays in `waiting for download` (`GPIO_STRAP_REG` bit 3 = 0). In that case, after removing the jumper:

```bash
esptool --port <port> --before no-reset --after watchdog-reset chip-id
```

Note: after that reset, `reset_reason` reports `USB`.

**Opening the serial port resets the board** (Linux toggles DTR/RTS when opening the USB-Serial/JTAG port): a reboot with reason `USB` will be logged. Do not open the serial monitor during power tests.
