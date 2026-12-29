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

### 2026-12-27: CPU load (bench firmware, engine as of `0b0ff15`)

`bytebeat_bench.uf2` on the module's Pico at 150 MHz: 3750 cycles per sample at 40 kHz. 560 settings a pass, 100 ms each. Every pass read `CHECK`. The custom set was an unedited copy of Originals, so the difference is the cost of running equations as custom code.

| Equations (passes) | Average load | Worst sample | Late samples per pass (of ~2.24 million) |
|---|---|---|---|
| GlitchStorm (8, 13) | 29 % | 139 % | 9,477–12,445 |
| Originals (9, 10) | 30 % | 139 % | 9,089–14,033 |
| Custom (5, 6, 11, 12) | 48 % | 183 % | 38,437–47,045 |

- The five worst settings in every pass read had **all the effects on**.
- **Built-in sets:** the worst settings were late 125 times in 4000 samples, once every 32. That is the engine's knob and CV work, all done on one sample.
- **Custom:** equation 16 (Song) with all effects on was late on about a third to half of its samples. That bench let one setting's delay carry over into the next, so these counts may be too high.
- Settings write during audio: 35–36 ms, at most 2 late samples.
- Passes 1–4 weren't read (scrolled away). GlitchStorm and Originals come from the later rounds.
- The Pico was restored from a full backup afterwards, verified.
- **The module has never been calibrated:** its saved values are the defaults. Still to do (test procedure 6.2).

**Changed afterwards:**
- Engine: the knob and CV work is spread over the 32 samples, and SPREAD = Neighbour no longer works out channel B twice. The sound is unchanged.
- Bench: a summary for each set and effect, shorter passes, stops by itself, keeps the module's settings.

**Second run, same day, with those changes** (% of the 3750-cycle budget; the worst setting of each kind):

| Effect | Originals: worst sample | Originals: highest average | Custom: worst sample | Custom: highest average | Custom: late |
|---|---|---|---|---|---|
| Off | 46.5 | 30.3 | 93.3 | 77.4 | 0 |
| Bitcrush | 49.1 | 32.0 | 96.6 | 79.4 | 0 |
| Cross-mod | 47.9 | 31.6 | 97.1 | 79.2 | 0 |
| Filter | 50.1 | 33.1 | 96.6 | 79.9 | 0 |
| Delay | 58.3 | 39.8 | 103.1 | 85.6 | 58 |
| Low pass gate | 53.0 | 34.3 | 100.5 | 81.5 | 118 |
| All | 67.8 | 49.3 | 117.2 | 97.2 | 2,719 |

- Late counts are of about 150,000 samples a row. Originals: none late anywhere.
- Every custom row's worst case is equation 16 (Song), which the editor page counts as 1118 cycles.
- The custom set still keeps up (average under 100 %), with single late samples that are caught up at once.
- At the page's limit of 1300 cycles, both channels with all effects on would average about 107 %: too much. About 1170 is the most that stays under 100 %, so the limit is now **1150**.
- GlitchStorm's rows had scrolled away and weren't read.
- The new module firmware was then loaded and works on the module.

### 2026-12-27: calibration

- Calibration run on the module (hold FX at power-up): it works.
- **PITCH tracking:** a sound tuned a little flat of C3; with +1 V into PITCH it moved up to the same amount flat of C4, so 1 V is one octave. Close enough. Only that one octave was checked, and no cents were recorded.
- Hard to tune to a standard pitch: most bytebeat sounds aren't steady, in-tune notes, so a tuner struggles to read them. The PITCH knob sets the starting pitch freely, so being flat of C at 0 V is not a calibration error.

### 2026-12-28: equations that hear the rack (firmware `70a1508`)

Tested on the module with `Clock test.uf2`, a custom set made with the equation editor:

- **New file plays by itself:** works. The module switches to a newly loaded equation file at power-up.
- **A/B at power-up:** steps through the sets, to the custom one (STATUS flashes purple).
- **Clocked tune (ALGO 0), nothing in CLOCK:** plays the same tune as the browser.
- **CLOCK (`clk`):** works.
- **RESET:** works.
- **The other channel (`other`):** works, in free mode.

Not checked yet: the pattern equations (ALGO 8–15), and the CPU load of this firmware, which does a little more work for each sample. Song with all effects on averaged 97 % before the change.

## Unit 2, board v0.1

### 2026-12-28: STATUS LED and assembly

- **3 mm bicolor LED (new batch):** common cathode, with the longest leg in the middle. The **shorter side leg lights red**.
- **Fitting it:** seen from the panel side with the board upright, the shorter leg goes in the **top** hole (pad 3), the longest in the middle (GND), and the other side leg in the bottom hole (square pad 1).
- Unit 2 is built.

### 2026-12-28: firmware and calibration

- Module firmware v2.0.0 loaded (this Mac's build, the same as the release apart from its build date).
- **Calibration run on the module** (hold FX at power-up): it works. No voltages or cents were recorded.
- Not recorded for this unit: the resistance and first-power readings, the hardware test, and the STATUS colours.
