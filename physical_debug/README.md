# Physical debug — Controller-Board Control Rev A

Physical bring-up log for the manufactured Rev A control PCB (ESP32-S3-WROOM-1).

**Start date:** November 10, 2026

## Current status

| Item | Status |
|---|---|
| +3V3 supply (U2 pin 2) | OK — 3.3 V via USB |
| EN (U2 pin 3) | OK — High after desoldering SW1 |
| USB enumeration | OK — `303a:1001` on `/dev/ttyACM0` |
| esptool communication | OK — ESP32-S3 v0.2, 4 MB flash, no PSRAM |
| Bootloader + partitions + test app | OK — Flashed and verified (Arduino IDE/CLI and PlatformIO) |
| IO0 (U2 pin 27) | OK — SW2 desoldered |
| Firmware running | OK — Boots from flash on USB plug-in (tested with `perif_test` and `wifi_telemetry`) |
| CAN (U7) | OK — Tested: transceiver echo without bus errors |
| I2C Mux (U4) | OK — Tested at 0x70. Note: SDA/SCL swapped on J14–J17 (fixed in harness) and missing per-channel pull-ups |
| Isens (U12 ACS725) | OK — Tested: ~318 mV no-load |
| Vsens (U11 INA226) | OK — **Resolved:** 0x40 collision with PCA9685 confirmed on board and fixed by moving PCA9685 to 0x41 ([06](06_i2c_ina226_pca9685_rework.md)). INA226 ID `0x5449` |
| PCA9685 (U9) | OK — At **0x41** after rework, MODE1 `0x11` |
| VBUS power | OK — Stable from 8 to 22 V; at 8 V the PSU current limit must be >= 300 mA ([07](07_power_review.md)) |
| BNO085 (U1) | OK — Mounted; used by micro-ROS firmware (`/imu`) |
| micro-ROS | OK — `/controller_board` node on ROS 2 Jazzy, tested over USB |
| SWARM integration | OK — Integrated into a SWARM robot, responded to motion commands sent over Wi-Fi from ROS 2 on a Raspberry Pi 5 slaved to the logic board ([video](https://youtu.be/ohQkxq8agtg)) |
| Wi-Fi telemetry | OK — Tested during power testing |
| Full self-test | OK — `controller_board_selftest` in flash: 8 PASS, 0 FAIL over Wi-Fi and USB ([09](09_self_test.md)) |
| Motors (U5/U6 DRV8874) | OK — Tested at 12 V with N20 and Faulhaber, free-run and stalled, up to 1.37 A sustained and 4.25 A peak across both channels, with VM from Power Board 2 ([11](11_n20_faulhaber_motor_tests.md)). Faulhaber draws more at partial duty (likely PWM ripple). Trace temperature not measured. Note: nFAULT and IPROPI not wired to ESP32 on Rev A |
| Vsens with battery/PSU | OK — INA226 measured 8.002 V with PSU at 8 V (VBUS + USB simultaneously) |
| 5VUSB when powered via VBUS | OK — ~2 V unloaded = D2 leakage only; 0 mV with 10 kOhm load. VBUS + USB simultaneously is safe ([07](07_power_review.md), P9) |

**Manufactured board assembly:** D1 unpopulated, R6 = 0 Ohm.

## Documents

| File | Contents |
|---|---|
| [01_usb_detection.md](01_usb_detection.md) | Diagnosis of why ESP32 was not enumerating over USB and chip readout |
| [02_sw1_sw2_errata.md](02_sw1_sw2_errata.md) | RESET/BOOT pushbutton footprint with swapped internal pin pairs |
| [03_bootloader_flashing.md](03_bootloader_flashing.md) | What was flashed, memory map, and flashing with ESP-IDF, PlatformIO, and Arduino IDE |
| [04_sw2_removal.md](04_sw2_removal.md) | Procedure and verification checklist for removing SW2 |
| [05_can_i2c_sensors_review.md](05_can_i2c_sensors_review.md) | Schematic review of CAN, I2C mux, Isens, and Vsens against datasheets |
| [06_i2c_ina226_pca9685_rework.md](06_i2c_ina226_pca9685_rework.md) | Procedure to move PCA9685 to address 0x41 |
| [07_power_review.md](07_power_review.md) | Review of VBUS, 5 V buck, 3V3, and VM (schematic + PCB) and power test plan |
| [08_wifi_telemetry.md](08_wifi_telemetry.md) | Wi-Fi telemetry firmware and PC monitor for power tests |
| [09_self_test.md](09_self_test.md) | Full self-test (peripherals + telemetry) over Wi-Fi and USB |
| [10_motor_bench.md](10_motor_bench.md) | DRV8874 motor test bench: firmware, automated tests, and load procedure |
| [11_n20_faulhaber_motor_tests.md](11_n20_faulhaber_motor_tests.md) | First motor test run (Nov 20): N20 and Faulhaber current curves, stall, dual-channel. Data in [`motor_tests/2026-11-20/`](motor_tests/2026-11-20/) |

## Test firmware

- [`bringup_hello/bringup_hello.ino`](bringup_hello/bringup_hello.ino): prints chip model, revision, flash, PSRAM, MAC, and uptime every second over native USB.
- [`platformio_bringup/platformio.ini`](platformio_bringup/platformio.ini): PlatformIO project compiling the same sketch with the board configuration.
- [`perif_test/perif_test.ino`](perif_test/perif_test.ino): every 5 s tests onboard I2C (INA226, PCA9685, BNO085), TCA9548A mux and its 4 channels, Isens (ACS725), and CAN (transceiver loopback). I2C checks are read-only. Expected output in [04_sw2_removal.md](04_sw2_removal.md).
- [`wifi_telemetry/`](wifi_telemetry/): firmware publishing Vbus, Isens, resets, and brownouts over Wi-Fi, plus `controller_board_monitor.py` for PC logging. See [08_wifi_telemetry.md](08_wifi_telemetry.md).
- [`controller_board_selftest/controller_board_selftest.ino`](controller_board_selftest/controller_board_selftest.ino): **current flash image.** Combines both: all peripheral tests (with verified read/write on INA226, PCA9685, and TCA9548A) over Wi-Fi and USB, plus telemetry. See [09_self_test.md](09_self_test.md).
- [`controller_board_motor_bench/`](controller_board_motor_bench/): motor test bench. PlatformIO firmware driving U5/U6 with ramping, current limit, and deadman timer. Web UI provides manual control, latched STOP (HALT until Release), and test sequences (sweep, step, reversal, continuous run, dual motor) with report and CSV export. `plot_runs.py` generates curves, time series, and tables from the CSVs. See [10_motor_bench.md](10_motor_bench.md).

Project usage examples (gesture-controlled arm: BNO085 IMU and PCA9685 servos) are in [`examples/`](../../examples/).
