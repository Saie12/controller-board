# 02 — Errata: Pushbuttons SW1 (RESET) and SW2 (BOOT)

**Date:** November 10, 2026

| # | Part | Affected Net | Effect | Board Status |
|---|---|---|---|---|
| E1 | SW1 (RESET) | EN (U2 pin 3) | EN shorted to GND → ESP32 permanently in reset, no USB enumeration | **SW1 desoldered** |
| E2 | SW2 (BOOT) | IO0 (U2 pin 27) | IO0 shorted to GND → always boots into download mode, firmware never runs | **Kept mounted intentionally** during flashing; removed afterward ([04_sw2_removal.md](04_sw2_removal.md)) |

## Root Cause: Footprint with Swapped Internal Pairs

The 4-pin tactile switch has pins internally connected **in pairs**; pressing connects one pair to the other. Continuity testing on the desoldered part confirmed which pins are internally shorted.

The custom footprint `Switch_4_pins:SW_SPST_B3S-1000_1_4_labels` numbers the pads such that **each internal pair has one pin on GND and the other on the signal**:

```
 KiCad Stock Footprint (B3S-1000)      Custom Footprint Used in Rev A
                                       (schematic: 1,2 = GND · 3,4 = EN / IO0)

  1 ●━━━━━━━━━━━━━━━● 1                1 ● GND ━━━━━━━━━━━━ EN ● 4   ← internal pair
                                                    [ ]
  2 ●━━━━━━━━━━━━━━━● 2                2 ● GND ━━━━━━━━━━━━ EN ● 3   ← internal pair

  ━━ = internally shorted inside switch
```

In the stock footprint, pads with the same number lie across the body (same internal pair). In the custom footprint, pads 1–2 are on one side and 3–4 on the other, so the signal is shorted to GND whether pressed or not.

Coordinates in `Custom_Footprints/Switch_4_pins.pretty/SW_SPST_B3S-1000_1_4_labels.kicad_mod`:

| Pad | Position (mm) | SW1 | SW2 |
|---|---|---|---|
| 1 | (−3.975, −2.25) | GND | GND |
| 2 | (−3.975, +2.25) | GND | GND |
| 3 | (+3.975, +2.25) | EN | IO0 |
| 4 | (+3.975, −2.25) | EN | IO0 |

The rest of both circuits is correct:

| Net | Components |
|---|---|
| EN (`Net-(SW1-A)`) | U2.3, R1 = 10 kΩ to +3V3, C3 = 0.1 µF to GND, SW1.3, SW1.4 |
| IO0 (`Net-(SW2-A)`) | U2.27, C4 = 0.1 µF to GND, SW2.3, SW2.4 (ESP32 internal pull-up) |

## How to Verify

Unpowered, continuity to GND:
- EN: at C3 or U2 pin 3 → beeps if SW1 is mounted.
- IO0: at C4 or U2 pin 27 → beeps if SW2 is mounted.

Powered: EN and IO0 measure ~0 V.

## Rework

**Option used (SW1):** desolder the switch. R1 pulls EN to 3.3 V.

**Alternative that keeps the button:** cut or lift **two diagonally opposite leads** (either diagonal). Each internal pair then touches only a single net and the switch works as intended: open at rest, signal pulled to GND when pressed.

**Without buttons on the board:**
- Reset: esptool resets the chip via USB-Serial/JTAG; manually, briefly short C3 (EN side) to GND, or unplug and replug USB.
- Download mode: esptool triggers it automatically via USB-Serial/JTAG; manually, hold C4 (IO0 side) to GND while resetting.

## Fix for Rev B

1. Use the stock footprint `Button_Switch_SMD:SW_SPST_B3S-1000` with a 2-pin symbol, **or** in the custom footprint swap pads 2 and 4 so 1–2 share the same internal pair:

   | Pad | Old Position | Fixed Position |
   |---|---|---|
   | 2 | (−3.975, +2.25) | (+3.975, −2.25) |
   | 4 | (+3.975, −2.25) | (−3.975, +2.25) |

2. **Verify the actual part:** the Datasheet field of SW1/SW2 points to APEM MULTIMEC 5E, while the footprint is for an Omron B3S-1000. Confirm with the purchased switch datasheet which pins are internally shorted.
3. Consider test pads on EN and IO0 for manual reset and download-mode entry if firmware disables USB.
