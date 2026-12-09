# Bytebeat: Pico 2 pin map (v0.1, 2026-12-09)

Source of truth for the schematic (`scripts/build_sch.py`, checked by `scripts/check_netlist.py`) and the firmware.

**Budget:** 21 digital and 3 ADC pins used, 2 spare (GP21, GP22, to test pads). LEDs, buttons, gates and the DAC sit on direct GPIO; the 8 knobs and 7 CVs go through two 74HC4051 muxes.

| GPIO | Pico pin | Net | Use |
|---|---|---|---|
| GP0 | 1 | LED_ALGO8 | ALGO LED, bit 3 (top of the column) |
| GP1 | 2 | LED_ALGO4 | ALGO LED, bit 2 |
| GP2 | 4 | LED_ALGO2 | ALGO LED, bit 1 |
| GP3 | 5 | LED_ALGO1 | ALGO LED, bit 0 (bottom) |
| GP4 | 6 | LED_DLY | FX LED: delay |
| GP5 | 7 | LED_XOR | FX LED: cross-mod |
| GP6 | 9 | LED_BIT | FX LED: bitcrush |
| GP7 | 10 | LED_GREEN | STATUS LED green anode: editing A (amber with red = linked) |
| GP8 | 11 | LED_RED | STATUS LED red anode: editing B |
| GP9 | 12 | GATE_RESET | RESET gate, inverted (MMBT3904): jack high = GPIO low |
| GP10 | 14 | GATE_CLOCK | CLOCK gate, inverted |
| GP11 | 15 | BTN_FX | FX button, 10k pull-up, press = 0 V |
| GP12 | 16 | MUX_S0 | Select bit 0, both 74HC4051s |
| GP13 | 17 | MUX_S1 | Select bit 1 |
| GP14 | 19 | MUX_S2 | Select bit 2 |
| GP15 | 20 | BTN_LINK | LINK button |
| GP16 | 21 | BTN_EDIT | A/B button |
| GP17 | 22 | DAC_CS | SPI0 CSn → MCP4822 ~CS |
| GP18 | 24 | DAC_SCK | SPI0 SCK (up to 20 MHz) |
| GP19 | 25 | DAC_SDI | SPI0 TX |
| GP20 | 26 | DAC_LDAC | ~LDAC: pulse low after writing A and B, so both outputs change together |
| GP21 | 27 | SPARE_21 | Spare, test pad |
| GP22 | 29 | SPARE_22 | Spare, test pad |
| GP26 | 31 | ADC_PITCH | ADC0: PITCH CV (±5 V, 1 % stage, two-point calibration, no mux) |
| GP27 | 32 | ADC_MUX_A | ADC1: mux A common (knobs) |
| GP28 | 34 | ADC_MUX_B | ADC2: mux B common (CVs) |
| ADC_VREF | 35 | +3.3VA | From the TPS7A2033 LDO (the module's own 200 Ω path is harmless) |
| 3V3 | 36 | +3V3 | Button and gate pull-ups |
| VSYS | 39 | VSYS | 5 V buck through a 1N5819WS (USB may be plugged in at the same time) |
| RUN | 30 | RUN | Test pad (reset) |

## Muxes (74HC4051, shared selects)

| Channel | Mux A (GP27) | Mux B (GP28) |
|---|---|---|
| X0 | ALGO knob | ALGO CV |
| X1 | PITCH knob | A CV |
| X2 | SPREAD knob | B CV |
| X3 | A knob | C CV |
| X4 | B knob | SPREAD CV |
| X5 | C knob | TIME CV |
| X6 | TIME knob | AMOUNT CV |
| X7 | AMOUNT knob | spare (100k to ground) |

## Levels

- **Knobs:** 0 V fully counter-clockwise, 3.3 V fully clockwise (pin 3 = 3V3A).
- **CV inputs are inverted:** ADC = 1.68 − 0.12 × CV, so +10 V reads 0.48 V, 0 V reads 1.68 V and −10 V reads 2.88 V. Calibrate the 0 V point in firmware.
- **PITCH:** ADC = 1.65 − 0.33 × V, ±5 V → 3.3..0 V. Two-point calibration (for example 0 V and 2 V) stored in flash.
- **DAC → outputs:** MCP4822 at gain 1× (its VDD is 3.3 V, so 2× is not allowed): 0..2.048 V. Output = 6 × 0.88 − 5 × Vdac: code 0 → +5.28 V, code 2112 → 0 V, code 4095 → −4.96 V. The stage inverts, so the firmware writes `2112 − sample` and clips to ±1983 codes (±4.96 V). Command word: bit 15 = A/B (0 = A), bit 13 = GA (1 = gain 1×), bit 12 = SHDN (1 = on), bits 11..0 data.
- **Gates:** high above about 2.4 V reads as GPIO low.
