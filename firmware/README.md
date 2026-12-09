# Bytebeat firmware

Raspberry Pi Pico 2 (RP2350) firmware for the Bytebeat module, board v0.1. Pins and levels: [hardware/docs/Pin map.md](../hardware/docs/Pin%20map.md); in code, `src/pins.h`.

**Status (2026-12-09):** the hardware test builds; not yet run on hardware. The module firmware (the `dsp/` engine on the Pico) comes next.

| Program | Build | What it's for |
|---|---|---|
| `bytebeat_hwtest` | `make firmware-hwtest` → `build/firmware-hwtest/bytebeat_hwtest.uf2` | Board bring-up: every LED, button, gate, knob, CV, PITCH and the DAC |

## Build

Uses CVSpeak's toolchain: Homebrew `cmake` and `picotool`, Arm GCC 10.3 or newer, and the Pico SDK 2.3.1. The SDK is found at `sdk/pico-sdk` (gitignored), else at `../CVSpeak/sdk/pico-sdk`, so nothing needs downloading if CVSpeak builds. From the repository root:

```sh
make firmware-hwtest
```

**Flash:** hold BOOTSEL on the Pico, plug in USB, drag the `.uf2` onto the `RP2350` drive. **Serial:** `screen /dev/tty.usbmodem* 115200` (any baud).

The DAC loop runs on core 1 at 40 kHz from SRAM (`copy_to_ram`); core 0 scans the controls and prints.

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
