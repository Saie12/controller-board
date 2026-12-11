# 01 — ESP32-S3 USB Detection

**Date:** November 10, 2026
**PC:** Linux (Ubuntu 24.04), user in `dialout` group, PlatformIO udev rules installed (covering `303a:1001`).

## Expected Behavior

The ESP32-S3 has a hardware USB-Serial/JTAG peripheral that the ROM bootloader enables on boot, **even with an empty flash**. With D− → IO19 (pin 13) and D+ → IO20 (pin 14), it should enumerate as:

```
ID 303a:1001 Espressif USB JTAG/serial debug unit   →   /dev/ttyACM0
```

## Symptom

With the board connected, the PC saw nothing: no new device in `lsusb`, no `/dev/ttyACM*`, and **no USB lines in the kernel log**:

```bash
journalctl -k --since "-30min" | grep -i -E "usb [0-9]|descriptor|enumerate"
# (empty)
```

Total silence in the kernel log is significant: if the chip were alive with D+/D− issues, errors like `device descriptor read/64, error -71` or `unable to enumerate USB device` would appear. With no log lines, the host never saw the D+ pull-up → the chip was not running (unpowered or held in reset) or the cable was power-only.

## Diagnosis

| Step | Measurement / Action | Result |
|---|---|---|
| 1 | +3V3 on U2 pin 2 powered via USB | 3.3 V OK |
| 2 | Routing check in `Controller-Board.kicad_pcb` (USB_P, USB_N, EN, IO0) + DRC | All routed, 0 unconnected items OK |
| 3 | EN (U2 pin 3) | **~0 V** FAIL → chip permanently held in reset |
| 4 | EN circuit check in netlist | R1 10 kΩ to +3V3, C3 0.1 µF to GND, SW1 between EN and GND → schematic correct |
| 5 | SW1 footprint check against KiCad stock | **Internal pairs swapped** → EN shorted to GND (see [02_sw1_sw2_errata.md](02_sw1_sw2_errata.md)) |
| 6 | Rework: SW1 desoldered | EN high, chip boots |

Verified USB path in the netlist:

| Signal | Connector J1 | Protection | ESP32-S3 |
|---|---|---|---|
| D− (`/USB_N`) | A7, B7 | U10 (TPD4E001) IO1 | U2.13 (IO19) |
| D+ (`/USB_P`) | A6, B6 | U10 (TPD4E001) IO2 | U2.14 (IO20) |
| CC1 / CC2 | A5 / B5 | R4 / R5 = 5.1 kΩ to GND | — |
| VBUS (`/5VUSB`) | A4, A9, B4, B9 | D2 (SS54) → `/5V` → U3 (AMS1117-3.3) | — |

## Detection After Rework

```
usb 1-2: new full-speed USB device number 5 using xhci_hcd
usb 1-2: New USB device found, idVendor=303a, idProduct=1001, bcdDevice= 1.01
cdc_acm 1-2:1.0: ttyACM0: USB ACM device
```

## Chip Readout (Read-Only)

```bash
~/.arduino15/packages/esp32/tools/esptool_py/5.3.1/esptool --port /dev/ttyACM0 flash-id
~/.arduino15/packages/esp32/tools/espefuse --port /dev/ttyACM0 summary
```

| Field | Value |
|---|---|
| Chip | ESP32-S3 (QFN56), revision v0.2 |
| Features | Wi-Fi, BT 5 (LE), dual core + LP core, 240 MHz |
| Crystal | 40 MHz |
| USB Mode | USB-Serial/JTAG |
| MAC | `80:45:6b:52:f6:2c` |
| Flash | 4 MB, quad, manufacturer 0x46, device 0x4016, 3.3 V |
| PSRAM | None → **ESP32-S3-WROOM-1-N4** module |
| Security eFuses | Unprogrammed: secure boot and flash encryption disabled; `DIS_DOWNLOAD_MODE`, `DIS_USB_JTAG`, `DIS_USB_SERIAL_JTAG` = 0 |
