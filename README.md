# Bytebeat (working name)

A two-channel bytebeat Eurorack module, prototyped in VCV Rack first (as CVSpeak was). The sound and control logic live in a shared core (`dsp/`) that the Pico 2 firmware will use unchanged. Plan and open questions: [PLAN.md](PLAN.md).

```bash
make            # build the VCV plugin (uses ../CVSpeak/sdk/Rack-SDK)
make vcv-link   # once: symlink into Rack's plugin folder; then quit Rack, make, reopen
make test       # core tests (make test-ubsan: with sanitizers)
make render     # build/render/eq00..15.wav + fx.wav
make panel      # res/Bytebeat.svg + src/panel_layout.hpp from tools/make_panel.py
```

## Panel (12 HP)

| Control | Does |
|---|---|
| **ALGO** | Equation 0–15 (GlitchStorm's set), shown in binary on the 4 LEDs. CV: ±5 V = ±8 steps |
| **PITCH** | How fast `t` runs: 256 Hz – 32.8 kHz. CV: 1 V/oct on top |
| **A, B, C** | The equation's variables, each mapped to that equation's own range (as GlitchStorm). CV: ±5 V = ±50 % |
| **SPREAD** | Linked mode: how far channel B departs from A. What it does is a context-menu choice: offset `t` (echo / width), detune (drift), shift A/B/C, or neighbour equation |
| **LINK** | Tap: linked ↔ free. Going free, both channels start from the current knobs |
| **A/B** + STATUS LED | Free mode: which channel the knobs edit (STATUS green = A, red = B). Amber = linked. Blinks until each knob passes the channel's stored value (pickup), so switching never jumps |
| **FX** + DLY / XOR / BIT | **Tap:** next effect, shown in binary (DLY = 4, XOR = 2, BIT = 1; all dark = off). **Hold 0.6 s:** keep it on when you move to another one; hold again to release it. Hold on "off" releases them all |
| | Lights: steady = on while selected; a wink every second = kept on; fast blink = kept on, and a knob hasn't passed its stored value yet |
| | TIME, AMOUNT and their CVs always control the selected effect. Kept effects hold their own settings. The chain runs in a fixed order: XOR, BIT, filter, gate, DLY |
| | DLY: lo-fi 8-bit delay, 10 ms – 2 s (a clock division when CLOCK is patched); AMOUNT = mix + feedback. Turning TIME while it plays warps the pitch like tape |
| | XOR: cross-mod between the channels; TIME picks XOR / AND / OR / ring / minus, AMOUNT crossfades into it |
| | BIT: TIME = sample-and-hold (1–32 samples), AMOUNT = bits (8 → 1) |
| | XOR + BIT (3), filter: resonant low-pass; TIME = cutoff (30 Hz – 16 kHz), AMOUNT = resonance |
| | DLY + BIT (5), low pass gate: AMOUNT = how far open (5 V on its CV opens it fully), TIME = decay (20 ms – 4 s). RESET plucks it. TIME fully down = a plain VCA |
| **RESET** | Rising edge: `t` = 0 on both channels |
| **CLOCK** | Sets the delay time from the clock period |
| **OUT A / OUT B** | ±5 V. DC removed (menu option); the hardware output is DC-coupled, so its firmware does the same |

Context menu: equation set (GlitchStorm or our own 16 originals); effects kept on; SPREAD mode; where CVs go in free mode (both channels or A only); DC removal.

## Notes

- `dsp/src/equations.cpp` ports GlitchStorm's `equations.h` with safe shifts and divides (the AVR returned values where x86/ARM crash). AVR `int` is 16 bits, so a few equations differ slightly from the Nano in some settings.
- The core runs at the host sample rate with a zero-order hold, as the hardware's DAC (MCP4822) will; the aliasing is part of the sound.

## Credits

- **Bytebeat** was named and popularized in 2011 by Ville-Matias Heikkilä (viznut). His [analysis](http://viznut.fi/texts-en/bytebeat_deep_analysis.html) explains how the formulas work.
- **The GlitchStorm set** comes from [GlitchStorm](https://github.com/spherical-sound-society/glitch-storm) by jc2046 (Spherical Sound Society), an Arduino bytebeat synth, ported here to 32-bit processors. Most of its equations are playable versions of formulas in viznut's 2011 [collection](https://web.archive.org/web/2012/http://pelulamu.net/countercomplex/music_formula_collection.txt). Matched by comparing the two:

  | ALGO | From |
  |---|---|
  | 0 | jounim |
  | 2, 3, 4, 13 | bear @ celephais |
  | 5 | viznut, after jaffa ("moon scanner") |
  | 6 | droid |
  | 7 | viznut |
  | 8 | xpansive ("Lost in Space") |
  | 10 | harism |
  | 11 | stephth |
  | 14, 15 | skurk + raer |

  1, 9 and 12 have no clear match there.
- **The Originals set** (`dsp/src/originals.cpp`) was written for this module.

## License

Software and hardware design files: [GPL-3.0-or-later](LICENSE), as in `plugin.json`. The GlitchStorm equations are credited above; no licence was found with the original source or the 2011 collection.
