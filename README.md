# Controller Board

KiCad design and bring-up workspace for a custom ESP32-S3 controller board:
dual DRV8874 motor drivers, BNO085/BNO055 IMUs, INA226/ACS725 current sensing,
TCA9548 I2C expansion, PCA9685 servo outputs, USB-C and XT60 power input.

## Layout

| Path | Contents |
| --- | --- |
| `Controller-Board.kicad_pro` / `.kicad_sch` / `.kicad_pcb` | KiCad project, schematics and PCB |
| `Symbols/`, `Footprints/`, `Custom_Footprints/` | Project symbol and footprint libraries |
| `AdaFruit_BNO055/`, `AdaFruit_BNO085/` | Adafruit sensor breakout libraries |
| `manufacturing/` | Gerber, drill and job outputs |
| `physical_debug/` | Bring-up, self-test, motor bench and telemetry firmware plus test logs |
| `3D_Models/` | STEP/WRL 3D models |
| `Datasheets/` | Reference datasheets |

## Notes

- `.copperpilot/` and `.history/` are local tool/cache folders and are not tracked.
- Firmware under `physical_debug/` is built with PlatformIO.