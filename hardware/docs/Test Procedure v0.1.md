# Bytebeat v0.1: test procedure

Board: `BYTEBEAT v0.1` (tag `hw-v0.1`; `archive/hw-v0.1/` has the schematic PDF, board PDFs, the interactive BOM and the parts list). 12 HP, 4-layer main board with all SMD on the back (JLC assembled), plus a separate front panel.
- General method: `../../../_tools/BENCH_TESTING.md`.
- Pins and levels: [Pin map.md](Pin%20map.md).
- Design notes: [Hardware Decisions.md](Hardware%20Decisions.md).
- Firmware and its bring-up list: [../../firmware/README.md](../../firmware/README.md). This document follows that list, with expected values and a place to write results.

**What's new on this board:** only the MCP4822 DAC and its output stage. The power, CV inputs, gates and muxes copy Palimpsest v0.2, which is built and working. Of the two new boards, this is the one most likely to work first time.

## Getting it ready for a demo quickly

1. **Assembly** (section 1).
2. **Power checks without the Pico** (sections 2 and 3, about 10 minutes).
3. **The hardware test firmware** (section 4, about 15 minutes): it proves every LED, knob, button, gate, CV and both outputs.
4. **The module firmware** (section 6): flash `bytebeat.uf2`. That's the demo.

If time is short, skip section 5's CV measurements: step 4.6 (knobs) and the TONE output in 4.10 are enough to know it'll play.

**Firmware** (built and up to date as of 2026-12-18):

| File | Build |
|---|---|
| `build/firmware-hwtest/bytebeat_hwtest.uf2` | `make firmware-hwtest` |
| `build/firmware/bytebeat.uf2` | `make firmware` |

To flash, hold BOOTSEL, plug in USB, and drag the file onto the `RP2350` drive. Serial: `screen /dev/tty.usbmodem* 115200`.

## What's on the board

| Block | Parts | Test points |
|---|---|---|
| Power | J13 2 × 5 header → D1 / D2 1N5819WS → ±12 V. U8 AP63205 buck → **+5V** → D3 → **VSYS** (Pico). U9 TPS7A2033 LDO → **+3.3VA** (DAC, pots, muxes, biases, Pico ADC_VREF). **+3V3** is the Pico's own regulator | TP1 +12V, TP2 −12V, TP3 +5V, TP6 VSYS, TP5 +3.3VA, TP4 +3V3, TP7 / TP8 GND |
| CV in ×7 (ALGO, A, B, C, SPREAD, TIME, AMOUNT) | TL074 inverting: 100k in, 12k feedback, + input at **CV_BIAS** 1.50 V. Out = **1.68 − 0.12 × Vin**; 1k + BAT54S clamp; to mux B | TP9 CV_BIAS, TP14 ADC_MUX_B |
| PITCH CV | TL074 inverting: 100k / 33k, **VOCT_BIAS** 1.24 V. Out = **1.65 − 0.33 × Vin** (±5 V → 3.3..0 V), straight to ADC0 | TP10 VOCT_BIAS, TP12 ADC_PITCH |
| CV jacks J1–J8 | TN lug to GND: unpatched reads a true 0 V | — |
| Gates (RESET, CLOCK) | MMBT3904 inverter: 100k series, 33k to GND (~2.4 V threshold), 1N4148W clamp, 10k pull-up. Jack high = GPIO low | TP17 GATE_RESET, TP18 GATE_CLOCK |
| DAC | U2 MCP4822 on 3V3A, SPI0 (GP17–20), gain 1×: 0..2.048 V. Powers up shut down | TP15 DAC_A, TP16 DAC_B |
| Outputs | U5A / U5B inverting ×−5 (20k / 100k), + input at **OUT_BIAS** = 0.88 V. Out = **5.28 − 5 × Vdac**, then 1k. Code 2112 = 0 V. DC coupled | TP11 OUT_BIAS |
| Muxes | U6 (mux A → ADC1): 8 knobs. U7 (mux B → ADC2): 7 CVs, X7 spare (100k to GND). Selects GP12–14 | TP13 ADC_MUX_A, TP14 ADC_MUX_B, TP22 MUX_B7 |
| Buttons, LEDs | FX, LINK, A/B on direct GPIO with 10k pull-ups. 7 single LEDs + red/green STATUS through 1k | — |
| Spares | GP21, GP22; RUN | TP20, TP21, TP19 RUN |

**Op-amps** (output pins 1 / 7 / 8 / 14 = units A / B / C / D):

| Chip | A (pin 1) | B (pin 7) | C (pin 8) | D (pin 14) |
|---|---|---|---|---|
| U3 TL074 | ALGO CV | A CV | B CV | C CV |
| U4 TL074 | SPREAD CV | TIME CV | AMOUNT CV | PITCH |
| U5 TL074 | OUT A | OUT B | spare (follower to GND) | spare (follower to GND) |

TL074: pin 4 = +12 V, pin 11 = −12 V.

## 1. Assembly (hand-fit parts)

33 hand-fit parts (`hardware/production/Bytebeat_hand_solder.csv`, or the iBOM). Front: 12 jacks, 8 pots, 3 buttons, 7 LEDs and the STATUS LED. Back: the Pico 2 sockets and the power header.

| # | Step | Check | Done |
|---|---|---|---|
| 1.1 | **Inspect the JLC side:** pin 1 of U2–U9, D1–D13 and Q1 / Q2 against the iBOM | | |
| 1.2 | **STATUS LED (D_LED8) pinout:** it must be **common cathode, cathode on the middle lead**. Check with the DMM's diode test: black on the middle lead, red on each outer lead: one glows green, the other red | footprint: pin 1 green anode, pin 2 cathode, pin 3 red anode. Colours swapped = fine (firmware fix, see 4.5). **Common anode = won't work** | |
| 1.3 | **Single LEDs:** the **square pad is the cathode** (short lead, flat side); the long lead (anode) goes in the round pad | | |
| 1.4 | **Pico orientation, before soldering anything.** Lay the Pico 2 on the back-side footprint, component side facing you (away from the main board). **Looking at the back of the board, the USB end goes to the right-hand edge** (it is the left edge seen from the front). With the USB end pointing up, pin 1 (GP0) is top-left, as on the Pico's own pinout | pin 1 / 2 / 3 = LED_ALGO8 / LED_ALGO4 / GND; pins 39 / 40 (VSYS / VBUS) at the USB end of the other row. Checked against the PCB 2026-12-18 | |
| 1.5 | **Sockets:** solder the two 1 × 20 female sockets (8.5 mm) with the Pico plugged in to keep them straight. Take the Pico out | | |
| 1.6 | **Power header J13:** **red stripe to −12 V**, pin 1 | | |
| 1.7 | **Panel parts:** jacks, pots, buttons and LEDs in, front panel on with the nuts finger-tight, then solder. Set the LED heights so they just reach their 3.2 mm holes. The four ALGO LEDs sit 4 mm apart: keep them straight | every shaft centred | |

## 2. Before power (Pico NOT fitted)

| #   | Check                                  | Expected                                    | Measured                                                  |
|-----|----------------------------------------|---------------------------------------------|-----------------------------------------------------------|
| 2.1 | Ohms +12V (TP1) → GND (TP7)            | climbs into the kΩ range. **Fail: a few Ω** | Over 3M                                                   |
| 2.2 | Ohms −12V (TP2) → GND                  | the same                                    | Over 3M                                                   |
| 2.3 | Ohms +5V (TP3) → GND                   | not a short                                 | Over 1M                                                   |
| 2.4 | Ohms +3.3VA (TP5) and +3V3 (TP4) → GND | not a short; TP4 → TP5 not 0 Ω              | TP5 to TP7 measures 1K, TP4 to TP5 measure many mega ohms |
| 2.5 | Ohms TP1 → TP2                         | not a short                                 | Over 3M                                                   |

## 3. First power, Pico NOT fitted

**Use a current limit** (bench supply ±12 V, 50 mA), or a meter in series with +12 V in a case.

Expected current: 3 × TL074 ≈ 17 mA per rail, plus a few mA on +12 V for the buck and the LDO's loads.

| #    | Check                                                                   | Expected                                                                       | Measured                                                                                            |
|------|-------------------------------------------------------------------------|--------------------------------------------------------------------------------|-----------------------------------------------------------------------------------------------------|
| 3.1  | +12 V current                                                           | **~20–25 mA**                                                                  |                                                                                                     |
| 3.2  | −12 V current                                                           | **~17 mA**                                                                     |                                                                                                     |
| 3.3  | TP1 / TP2                                                               | ≈ **±11.7 V**                                                                  | From TP1 to TP2 I measure 23.3V, from TP7 to TP1 I measured 11.7V, From TP7 to TP2 I measure -11.5V |
| 3.4  | +5V TP3                                                                 | **5.0 V** (±2 %)                                                               | 5V                                                                                                  |
| 3.5  | VSYS TP6                                                                | up to 5 V with no load                                                         | 5V                                                                                                  |
| 3.6  | +3.3VA TP5                                                              | **3.30 V**                                                                     | 3.3V                                                                                                |
| 3.7  | +3V3 TP4                                                                | **0 V** (made by the Pico)                                                     | 0V                                                                                                  |
| 3.8  | CV_BIAS TP9 / VOCT_BIAS TP10 / OUT_BIAS TP11                            | **1.50 / 1.24 / 0.88 V**                                                       | 1.5V / 1.23V /0.88V                                                                                 |
| 3.9  | CV stage outputs, nothing patched: U3 pins 1, 7, 8, 14; U4 pins 1, 7, 8 | **1.68 V** each                                                                | ✅                                                                                                   |
| 3.10 | PITCH: U4 pin 14 (and TP12)                                             | **1.65 V**                                                                     | ✅                                                                                                   |
| 3.11 | DAC_A / DAC_B (TP15 / TP16)                                             | ~**0.85 V** (the DAC is shut down: 500k to GND, pulled up by the output stage) | ✅                                                                                                   |
| 3.12 | OUT A / OUT B jack tips                                                 | ≈ **+1.05 V**                                                                  | ✅                                                                                                   |
| 3.13 | Touch each chip after 1 minute                                          | none warm. **A hot chip = unplug**                                             |   ✅                                                                                                 |

**Stop here if anything is off.**

## 4. Pico fitted, hardware test firmware

| # | Step | Expected | Measured |
|---|---|---|---|
| 4.1 | Flash `bytebeat_hwtest.uf2` onto the Pico **on its own**, by USB. Unplug it. Power off; plug the Pico into the sockets | | |
| 4.2 | Power on (limit 100 mA). +12 V current | **~40–60 mA** | |
| 4.3 | +3V3 TP4 / +3.3VA TP5 / VSYS TP6 | 3.3 / 3.30 / ~4.7 V | |
| 4.4 | **Lamp test at power-up:** ALGO 8, 4, 2, 1; DLY, XOR, BIT; STATUS green, red, amber | all nine, in that order | |
| 4.5 | STATUS colours | green first, then red. **Swapped:** swap `kLedGreen` / `kLedRed` in `firmware/src/pins.h`. **Dark in one colour:** that lead or its 1k. **Dark in both:** not common cathode | |
| 4.6 | **Knobs:** serial (plug USB in with rack power on), each knob in % | 0 at CCW → 100 at CW, for all 8. ALGO also shows 0–15 on the ALGO LEDs. **100 → 0 = a reversed pot** | |
| 4.7 | **Buttons:** FX, LINK, A/B | each prints 1 while held. LINK held = every LED on | |
| 4.8 | **Gates:** 5–10 V into CLOCK, then RESET | STATUS green for CLOCK, red for RESET | |
| 4.9 | Unpatched CVs on serial | every CV ~**0 V** (±0.1), the mux B spare ~**0.000 V** | |
| 4.10 | **FX → TONE** (DLY lit): scope on OUT A and OUT B; TP15 / TP16 | clean sines: OUT A **220 Hz**, OUT B **440 Hz**, about **±4.4 V**. DAC pins 0..2.048 V | |
| 4.11 | **FX → DC** (XOR lit): turn the A and B knobs, DMM on each output | follows the printed expected value: CCW ≈ **+5.28 V**, CW ≈ **−4.96 V** | |
| 4.12 | **FX → ZERO** (BIT lit) | both outputs ≈ **0 V**. Note the offset: | |
| 4.13 | **FX → OFF** (no FX LED) | both ≈ **+1.05 V** (DAC shut down) | |
| 4.14 | Serial "late" count | stays **0** | |

## 5. CV inputs

With the hardware test running, read each CV in volts on the serial line. Hold **A/B** to see the ALGO CV on the ALGO LEDs (−5 V → 0, 0 V → 7–8, +5 V → 15).

| # | Input | Vin | Serial reads | Op-amp out (if it's wrong) | Measured |
|---|---|---|---|---|---|
| 5.1 | each of ALGO, A, B, C, SPREAD, TIME, AMOUNT | 0 V (patched to GND) | 0.0 V | 1.68 V | |
| 5.2 | the same | +5 V | +5.0 V (±0.1) | 1.08 V | |
| 5.3 | the same | −5 V | −5.0 V | 2.28 V | |
| 5.4 | the same | +10 / −10 V | ±10 V | 0.48 / 2.88 V | |
| 5.5 | PITCH | 0 V and +2.000 V | note the raw ADC values (calibration) | 1.65 / 0.99 V | |
| 5.6 | any CV at the rails (±12 V) | | clamped, no lock-up | ADC side within −0.3..3.6 V | |

## 6. Module firmware: the demo

| # | Step | Expected | Measured |
|---|---|---|---|
| 6.1 | Flash `bytebeat.uf2` (Pico out of the board, or rack power off while on USB) | | |
| 6.2 | **Calibrate** (once): hold **FX** while powering up, release. ALGO LEDs blink: unpatch every CV, press **A/B**. FX LEDs blink: patch exactly **+2.000 V** into PITCH (check with the DMM), press **A/B**. Every LED on: **A** knob = brightness, **B** knob = STATUS red/green balance, press **A/B**. **FX** skips a step | STATUS flashes green twice per stored step; red = the reading was implausible (nothing stored). Skip the PITCH step if you have no accurate 2 V | |
| 6.3 | OUT A and OUT B into a mixer, low level. Turn **ALGO** through all 16 | 16 different bytebeats; the ALGO LEDs count in binary | |
| 6.4 | **PITCH** | faster / slower; no zipper noise | |
| 6.5 | **A, B, C** | each changes the pattern | |
| 6.6 | **LINK**, then **A/B** | free mode: STATUS green / red shows the channel being edited; it blinks until each knob passes its stored value | |
| 6.7 | **FX** through DLY, XOR, BIT with **TIME** and **AMOUNT** | each effect works; TIME on DLY warps like tape | |
| 6.8 | **CLOCK** into the jack with DLY on | delay time follows the clock | |
| 6.9 | **RESET** triggers | the patterns restart together | |
| 6.10 | Power off and on | settings restored (saved 3 s after the last change) | |
| 6.11 | Outputs with ALGO on a quiet equation | note any hum or whine (buck, SPI, LED switching) | |

## 7. Results

Write the measurements and anything that needed fixing in `hardware/docs/Build Log.md`, with the date. Board v0.2 candidates go in `Hardware Decisions.md`.
