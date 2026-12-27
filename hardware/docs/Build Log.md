# Bytebeat: build log

## Unit 1, board v0.1

### 2026-12-18: assembly and first power (no Pico)

- PCBs and panel arrived 2026-12-18. Hand-fit parts soldered with the panel fitted.
- **STATUS LED:** no 3 mm common-cathode red/green LED on hand. Fitted a **5 mm** common-cathode bicolor and **drilled the panel hole out to 5 mm**. Unit 1 only: 3 mm parts are ordered, and later boards keep the 3 mm hole (decided 2026-12-26).
- Pico 2 footprint checked against the official pinout before fitting the sockets: all 40 pins correct, not mirrored.

**Section 2, resistance (power off):**

| Check | Measured | Note |
|---|---|---|
| +12V → GND | > 3 MΩ | |
| −12V → GND | > 3 MΩ | |
| +5V → GND | > 1 MΩ | |
| +3.3VA → GND | **1 kΩ** | Expected: the eight 10k pots sit across 3V3A (1.25k in parallel), plus the bias dividers. Not a short |
| +3V3 → +3.3VA | many MΩ | separate supplies, as designed |
| +12V → −12V | > 3 MΩ | |

**Section 3, first power without the Pico:** all as expected.

| Check | Expected | Measured |
|---|---|---|
| +12V / −12V (TP1 / TP2 to GND) | ±11.7 V | +11.7 / −11.5 V (23.3 V across) |
| +5V / VSYS / +3.3VA / +3V3 | 5.0 / ≤5 / 3.30 / 0 V | 5.0 / 5.0 / 3.3 / 0 V |
| CV_BIAS / VOCT_BIAS / OUT_BIAS | 1.50 / 1.24 / 0.88 V | 1.50 / 1.23 / 0.88 V |
| CV stage outputs, PITCH, DAC pins, OUT jacks | 1.68 / 1.65 / ~0.85 / ~1.05 V | ✅ |
| Chips after 1 minute | cool | ✅ |
| Supply currents | ~20–25 / ~17 mA | not recorded |

Next: section 4, the Pico with `bytebeat_hwtest.uf2`.

### 2026-12-18: Pico fitted, hardware test firmware

- USB plugged in with rack power on. Serial read from the Mac (`/dev/cu.usbmodem…`, 115200).
- Late samples 0; TONE mode running; gates and buttons read 0 at rest.
- **First readings: every CV read +3.1 to +3.2 V and PITCH +1.04 V unpatched** (the ADC saw about 1.30 V where TP12 measured 1.64 V with the DMM). Knobs read correctly at both ends. TP5 3.3 V, TP9 1.5 V, TP12 1.64 V.
- **A few minutes later, without a firmware change, the readings were correct:** PITCH ADC 1.634 V (+0.05 V), CVs +0.10 to +0.13 V, spare 0.057 V. PITCH knob 47 % with its wiper at 1.56 V (1.56 / 3.3 = 47 %). Cause of the first readings unknown (power sequence? a rail still coming up?). Watch for it at the next power-up.
- The remaining +0.1 V CV offset is normal: about 12 mV at the ADC, removed by the calibration step (6.2).
- **Lamp test passed:** all nine LEDs, STATUS green → red → amber, so the 5 mm bicolor is the right way round.
- **TONE:** both outputs show clean sines on the scope (OUT A 220 Hz, OUT B 440 Hz).
- **Module firmware `bytebeat.uf2` flashed and playing** (2026-12-18), ready for the meetup.
