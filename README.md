# Controller Board

A custom 4-layer KiCad 10 robotics and actuator controller board built around an **ESP32-S3-WROOM-1** module. It integrates dual brushed DC motor drivers, a 16-channel PWM servo controller, an 8-channel I2C multiplexer, a 9-DOF IMU, CAN bus, and voltage/current telemetry.

## 3D Views

### Top View
![Controller Board Top View](docs/images/pcb-3d-top.png)

### Isometric View
![Controller Board Isometric View](docs/images/pcb-3d-iso.png)

### Bottom View
![Controller Board Bottom View](docs/images/pcb-3d-bottom.png)

## Hardware Architecture

| Subsystem | Sheet | Key Components | Purpose |
| --- | --- | --- | --- |
| **MCU & USB-C** | `Controller-Board.kicad_sch` | `ESP32-S3-WROOM-1-N4`, `USB4105-GF-A-060`, `TPD4E001DBVR`, `SMBJ5.0A` | Main Wi-Fi/BLE MCU, USB-C 2.0 with CC 5.1 kΩ resistors, ESD/TVS protection, `RESET` & `BOOT` buttons |
| **Power Regulation** | `logic.kicad_sch`, `Controller-Board.kicad_sch` | `TPS54331DR` (5 V buck), `AMS1117-3.3` (3.3 V LDO), `XT60-F` inputs | Dual XT60 power inputs (`VM`/`Vbat`), 5 V step-down buck (`15 uH` inductor, `B340A`), 3.3 V logic rail |
| **Motor Drivers (2x)** | `Driver.kicad_sch` | `DRV8874PWPR` (2x), `100 uF 50 V` bulk caps, screw terminals | Dual H-bridge brushed DC motor drivers with dedicated screw terminal outputs |
| **Servo & I2C Expansion** | `MuxServos.kicad_sch`, `Controller-Board.kicad_sch` | `PCA9685PW`, `TCA9548APWR`, 5x 3-pin servo headers, 4x JST-EH 4-pin | 16-channel 12-bit PWM servo driver (5 headers populated) and 8-channel I2C mux with 4.7 kΩ pull-ups |
| **IMU** | `Controller-Board.kicad_sch` | Adafruit `BNO085` (`4754`) | 9-DOF orientation and motion sensing |
| **CAN Bus** | `Controller-Board.kicad_sch` | `SN65HVD230DR`, `120 Ω` termination, `JST_ZH` 2-pin | 3.3 V CAN transceiver interface |
| **Current & Voltage Sensing** | `Current_Sensor.kicad_sch`, `Voltage_Sensor.kicad_sch` | `ACS725LLCTR-10AU-T`, `INA226AQDGSRQ1` | Hall-effect current sensing and I2C bus voltage/power monitoring |

## PCB Specifications

- **Dimensions:** 94.0 × 88.0 mm (3.70 × 3.46 in)
- **Layer Stackup:** 4-layer (`F.Cu`, `In1.Cu` power plane, `In2.Cu` signal, `B.Cu`)
- **Component Count:** 98 footprints (57 SMD, 41 through-hole)
- **Design Tool:** KiCad 10 (`Controller-Board.kicad_pro`)

## Repository Structure

| Path | Contents |
| --- | --- |
| `Controller-Board.kicad_pro` | KiCad project file and design settings |
| `Controller-Board.kicad_pcb` | 4-layer PCB layout |
| `Controller-Board.kicad_dru` | Custom design rules |
| `Controller-Board.kicad_sch` | Top-level schematic |
| `logic.kicad_sch` | 5 V buck regulator (`TPS54331DR`) hierarchical sheet |
| `Driver.kicad_sch` | `DRV8874PWPR` motor driver hierarchical sheet |
| `MuxServos.kicad_sch` | `PCA9685PW` servo controller hierarchical sheet |
| `Current_Sensor.kicad_sch` | `ACS725` current sensor hierarchical sheet |
| `Voltage_Sensor.kicad_sch` | `INA226` voltage/power sensor hierarchical sheet |
| `Symbols/`, `Footprints/`, `Custom_Footprints/` | Project-local symbol and footprint libraries |
| `AdaFruit_BNO055/`, `AdaFruit_BNO085/`, `ul_TPD4E001DBVR/` | Vendor/breakout symbol and footprint libraries |
| `3D_Models/`, `3dmodels/` | STEP and WRL 3D component models |
| `Datasheets/` | Reference component datasheets |
| `manufacturing/` | Gerber files, BOM (`Controller-Board-BOM.csv`), and pick-and-place (`Controller-Board-pos.csv`) |
| `docs/images/` | High-resolution 3D PCB renders used in documentation |

## Version Control & Local State

- Local tool caches and KiCad user session files (`.copperpilot/`, `.history/`, `*.kicad_prl`, backups) are excluded via `.gitignore`.
- Fabrication outputs in `manufacturing/` are tracked alongside the KiCad source files.
