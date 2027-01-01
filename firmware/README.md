# Bytebeat firmware

Raspberry Pi Pico 2 (RP2350) firmware for the Bytebeat module, board v0.1. Pins and levels: [hardware/docs/Pin map.md](../hardware/docs/Pin%20map.md); in code, `src/pins.h`.

**Status (2026-12-28):** runs on the module ([build log](../hardware/docs/Build%20Log.md)). To install it without building, use `bytebeat.uf2` from the [latest release](https://github.com/soggybag/Bytebeat/releases/latest).

| Program | Build | What it's for |
|---|---|---|
| `bytebeat` | `make firmware` → `build/firmware/bytebeat.uf2` | The module |
| `bytebeat_hwtest` | `make firmware-hwtest` → `build/firmware-hwtest/bytebeat_hwtest.uf2` | Board bring-up: every LED, button, gate, knob, CV, PITCH and the DAC |
| `bytebeat_bench` | `make firmware-bench` → `build/firmware-bench/bytebeat_bench.uf2` | A bare Pico 2, no board: audio-loop timing under every setting, and a flash save check |

## Build

Uses CVSpeak's toolchain: Homebrew `cmake` and `picotool`, Arm GCC 10.3 or newer, and the Pico SDK 2.3.1. The SDK is found at `sdk/pico-sdk` (gitignored), else at `../CVSpeak/sdk/pico-sdk`, so nothing needs downloading if CVSpeak builds. From the repository root:

```sh
make firmware          # the module
make firmware-hwtest   # the bring-up test
make firmware-bench    # bare Pico 2 bench
```

**Flash:** hold BOOTSEL on the Pico, plug in USB, drag the `.uf2` onto the `RP2350` drive. **Serial:** `screen /dev/tty.usbmodem* 115200` (any baud).

Both run from SRAM (`copy_to_ram`). The module firmware runs the Pico at **192 MHz** (rated 150) with the core at 1.15 V, so 48 kHz leaves 4000 cycles for each sample; the clock settings are `MODULE_CLOCK` in `CMakeLists.txt`. Core 1 runs the audio at 48 kHz; core 0 scans the controls every millisecond, runs the LEDs and buttons, and prints.

## Bench (`src/bench.cpp`)

It needs only a Pico 2 and USB, and also runs on the Pico in the module (rack power on, OUT A and OUT B unpatched: the noise is loud and random). Flash `bytebeat_bench.uf2`, then open the serial port: nothing runs until a serial monitor connects, so the start is never missed. Flash `bytebeat.uf2` again afterwards. The settings, calibration and custom equations stay as they were.

- **Timing.** Core 1 runs the module's per-sample work (engine, DC removal, DAC write over SPI, which works with nothing attached) at 48 kHz and counts CPU cycles per sample. Core 0 steps through every equation × effect (each alone, then all together) × mode (Offset, Detune, Vars, Neighbour, free): 560 settings, 25 ms each, about 15 s a pass. Knobs and CVs go to extreme or random values. Odd passes put PITCH at the top (+5 V on its CV); even passes run a 20 Hz clock and a reset every 0.5 s. The first 64 samples after each change of setting aren't counted.
- **Passes:** two each for GlitchStorm, Originals and, if a file is loaded, the custom set: about a minute and a half in all.
- **Flash during audio.** Halfway through each pass it writes the settings sector, as the module does after a change, and counts late samples during the write.
- **Each pass prints** the average load, the five worst settings (peak cycles, % of the 4000-cycle budget) and the late samples. `PASS` = no late samples and the worst sample under 70 % of the budget.
- **The summary** at the end gives, for each set and effect, the worst sample, the highest average of any one setting, and the late samples. An average over 100 % can't keep up; a peak over 100 % is a late sample. Any key prints it again.
- **Flash check.** At power-up it saves the settings with DC removal flipped, reads them back, then saves the originals again.

## The module (`src/main.cpp`)

The sound and the control logic are the shared engine in `dsp/`, the same code as the VCV plugin, so the module behaves like it. `main.cpp` only connects the engine to the panel, as `src/Bytebeat.cpp` does in VCV.

- **Audio:** 48 kHz, both channels latched together by ~LDAC. The loop works 16 samples (0.33 ms) ahead and core 1's SysTick interrupt sends them on exact ticks: writing each as soon as it was ready moved it by however long its equation took, which was heard as grit. The engine's ±1 becomes ±5 V; DC removal (8 Hz high-pass, as VCV's menu option) is on by default.
- **Knobs:** smoothed, with a 0.3 % dead band so a resting knob doesn't jitter; ALGO has hysteresis so it never flickers between two equations. **CVs** are read every millisecond and steadied (`steady.h`): converter noise is smoothed hard, a real move passes in a few milliseconds. PITCH is averaged more for V/oct.
- **Serial** prints every 2 s: the equation; `load`, the average time per sample (% of the time available); the slowest sample; the fewest samples that were ready (of 16); and `dry`, ticks since power-up with none ready, which can be heard. The second line is about settings: whether they loaded at power-up, and how many saves there have been and failed tries.
- **RESET / CLOCK** are read by the audio loop every sample.
- **LEDs** as VCV: ALGO = equation number in binary, FX LEDs = effect in binary (see the main README), STATUS green = editing A, red = editing B, amber = linked, blinking while a knob waits for pickup.
- **Saved in flash** (3 s after the last change): linked / free, which channel is edited, effect, SPREAD mode, CV target, the stored knob values in free mode, DC removal and the calibration. Flash writes don't interrupt the audio (core 1 never touches flash).

### Where VCV has a context menu

| Gesture | Does |
|---|---|
| **A/B while linked** | Next SPREAD mode. The ALGO LEDs show it for 1.5 s: ALGO 8 = Offset, 4 = Detune, 2 = Vars, 1 = Neighbour |
| **Hold A/B 1 s while free** | CV target: both channels ↔ A only. STATUS flashes green = both, red = A only. (A short press still switches A/B) |
| **LINK held at power-up** | DC removal on / off. STATUS flashes green = on, red = off |
| **FX held at power-up** | Calibration (below) |

### Calibration (once per module)

Hold **FX** while powering up, then release it.

1. **ALGO LEDs blink:** unpatch every CV input and press **A/B**. Stores each CV input's 0 V point and PITCH's. (Unpatched jacks read 0 V: their TN lugs are grounded.)
2. **FX LEDs blink:** patch exactly **+2.000 V** into PITCH (a precise source or a calibrated keyboard / quantizer, checked with a DMM) and press **A/B**. Stores PITCH's volts-per-octave gain.

3. **Every LED on:** the **A** knob sets how bright they are, and **B** the STATUS LED's colour balance: left dims red, right dims green (or blue), the middle leaves both full. Press **A/B** to keep it. For amber when linked, turn B until STATUS looks yellow.

To change only the LEDs, press **FX** twice to skip steps 1 and 2.

**FX** skips a step. STATUS flashes green twice when a step is stored, red when the reading is implausible (nothing is stored then). The serial port prints each step.

## Hardware test: what it does

1. **Power-up lamp test:** ALGO 8, 4, 2, 1, then DLY, XOR, BIT, then STATUS green, red, and amber (both).
2. **Then, live:**

| Control | Shows |
|---|---|
| ALGO knob | ALGO LEDs as a 4-bit number, 0 (CCW) to 15 (CW) |
| hold **A/B** | ALGO LEDs show the **ALGO CV** instead: −5 V → 0, 0 V → 7–8, +5 V → 15 |
| hold **LINK** | every LED on |
| **CLOCK** gate | STATUS green |
| **RESET** gate | STATUS red |
| **FX** | next output mode; the lit FX LED shows which |

| FX LED | Output mode | Expect |
|---|---|---|
| DLY | TONE | OUT A 220 Hz, OUT B 440 Hz sine, about ±4.4 V |
| XOR | DC | OUT A follows the A knob, OUT B the B knob: CCW ≈ +5.28 V, CW ≈ −4.96 V (inverted; the serial line prints the expected value) |
| BIT | ZERO | both at code 2112: about 0 V (note the actual offset) |
| none | OFF | DAC shut down (its outputs switch to ~500 kΩ to ground): both jacks about +1.05 V |

3. **Serial, twice a second:** knobs in %, CVs in volts (after undoing the input stage), the spare mux channel (should read ~0 V), PITCH in volts and raw, gates, buttons, output mode, expected output volts, and late DAC samples (should stay 0).

## Bring-up order (board v0.1)

**Without the Pico** (sockets empty), bench supply with current limit about 100 mA per rail:

1. Power header: red stripe = −12 V. Check the +12 V and −12 V draw is small (tens of mA: three TL074s). **+12 V** TP1, **−12 V** TP2, GND TP7 / TP8.
2. **+5 V** TP3 (buck), **VSYS** TP6 (after the Schottky: up to 5 V unloaded, about 4.7 V with the Pico), **3V3A** TP5 3.30 V. **+3V3** TP4 comes from the Pico's own regulator, so it reads 0 until the Pico is in.
3. **CV_BIAS** TP9 1.50 V, **VOCT_BIAS** TP10 1.24 V, **OUT_BIAS** TP11 0.88 V.
4. The DAC powers up shut down (outputs ~500 kΩ to ground): OUT A / OUT B ≈ +1.05 V.

**With the Pico** (flash `bytebeat_hwtest.uf2` first, by USB, then plug it in):

5. Lamp test: all 9 LEDs, STATUS shows both colours. A STATUS LED that stays dark in one colour may have its anodes swapped (swap `kLedGreen` / `kLedRed` in `pins.h`); dark in both = wrong pinout (must be common cathode).
6. Turn each knob: its % goes 0 → 100 CW. A knob that goes 100 → 0 is wired backwards.
7. Each CV jack with a known voltage (0 V, +5 V, −5 V): the matching CV reads it within about ±0.1 V. Unpatched CVs read about 0 V. Mux B "spare" ~0.000 V.
8. PITCH: 0 V and +2 V in; note the raw ADC values (two-point calibration for the module firmware).
9. Gates: 5–10 V on RESET / CLOCK lights STATUS red / green.
10. Buttons: each prints 1 while held.
11. FX → TONE: DAC A / B at TP15 / TP16 (0..2.048 V), both jacks on the scope, clean sines, A at half B's frequency. FX → DC: sweep the A / B knobs, measure with a DMM against the printed value. FX → ZERO: measure the offset. FX → OFF: about +1.05 V.
12. Late samples stay at 0.

Record the results in `hardware/docs/Build Log.md`.
