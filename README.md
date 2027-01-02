# Bytebeat (working name)

A two-channel bytebeat Eurorack module, and the same module for VCV Rack. The sound and control logic live in a shared core (`dsp/`) that both use. Plan and open questions: [PLAN.md](PLAN.md).

- **[Equation editor](https://soggybag.github.io/Bytebeat/):** write your own equations in a browser, hear them, and load them into the module or VCV Rack.
- **[Writing bytebeat equations](https://soggybag.github.io/Bytebeat/guide.html):** a guide with examples to play.
- **[Function reference](https://soggybag.github.io/Bytebeat/functions.html):** everything you can call in an equation, each with an example.
- **[Quick Reference](docs/Quick%20Reference.md):** the controls and the built-in equations.

## Install

Everything is on the **[latest release](https://github.com/soggybag/Bytebeat/releases/latest)**.

### VCV Rack

You need the free [VCV Rack 2](https://vcvrack.com/Rack).

1. Download the file for your computer:

   | Computer | File ends in |
   |---|---|
   | Mac with Apple Silicon (M1 or later) | `mac-arm64.vcvplugin` |
   | Mac with an Intel processor | `mac-x64.vcvplugin` |
   | Windows | `win-x64.vcvplugin` |
   | Linux | `lin-x64.vcvplugin` |

2. In Rack, choose **Help → Open user folder**. Put the file in the folder there whose name starts with `plugins-`. Don't unpack it.
3. Restart Rack. **Bytebeat** is in the module browser, under the brand Super-Freq.

To update, do the same with the new file.

### The module's firmware

1. Download `bytebeat.uf2`.
2. Turn the rack off. Hold BOOTSEL on the Pico while you plug its USB cable into your computer.
3. Drag the file onto the RP2350 drive that appears. The drive disappears when it's done.
4. Unplug USB and turn the rack on.

Settings, calibration and custom equations stay as they were.

## Build it yourself

The plugin needs the [Rack SDK](https://vcvrack.com/manual/Building#Setting-up-your-development-environment) in `sdk/Rack-SDK`, or `RACK_DIR` set to where it is. For the firmware, see [firmware/README.md](firmware/README.md).

```bash
make            # build the VCV plugin
make dist       # package it as dist/Bytebeat-<version>-<os>-<cpu>.vcvplugin
make vcv-link   # once: symlink into Rack's plugin folder; then quit Rack, make, reopen
make firmware   # build/firmware/bytebeat.uf2
make test       # core tests (make test-ubsan: with sanitizers)
make render     # build/render/eq00..15.wav + fx.wav
make panel      # res/Bytebeat.svg + src/panel_layout.hpp from tools/make_panel.py
```

### Releases

GitHub Actions ([`build.yml`](.github/workflows/build.yml)) runs the tests and builds the firmware and all four plugins whenever the code changes on `main`. To publish a release:

1. Set `"version"` in `plugin.json` (e.g. `2.0.1`). The first number stays 2, to match Rack 2. Add what changed to [CHANGELOG.md](CHANGELOG.md) under the same number: it becomes the release notes.
2. Commit, then `git tag v2.0.1 && git push origin main v2.0.1`.

If a Mac build fails because GitHub had no Mac free, choose **Re-run failed jobs** on the run's page.

## Panel (12 HP)

| Control | Does |
|---|---|
| **ALGO** | Equation 0–15 of the chosen set (new modules start on Originals), shown in binary on the 4 LEDs. CV: ±5 V = ±8 steps |
| **PITCH** | How fast `t` runs: 256 Hz – 32.8 kHz. CV: 1 V/oct on top |
| **A, B, C** | The equation's variables, each mapped to that equation's own range (as GlitchStorm). CV: ±5 V = ±50 % |
| **SPREAD** | Linked mode: how far channel B departs from A. What it does is a context-menu choice: offset `t` (echo / width), detune (drift), shift A/B/C, or neighbour equation |
| **LINK** | Tap: linked ↔ free. Going free, both channels start from the current knobs |
| **A/B** + STATUS LED | Free mode: which channel the knobs edit (STATUS green = A, red = B). Amber = linked. Blinks until each knob passes the channel's stored value (pickup), so switching never jumps |
| **FX** + DLY / XOR / BIT | **Tap:** next effect, shown on the three lights (all dark = off). **Hold 0.6 s:** keep it on when you move to another one; hold again to release it. Hold on "off" releases them all |
| | Lights: steady = on while selected; a wink every second = kept on; fast blink = kept on, and a knob hasn't passed its stored value yet |
| | TIME, AMOUNT and their CVs always control the selected effect. Kept effects hold their own settings. The chain runs in a fixed order: XOR, BIT, filter, gate, DLY |
| | DLY: lo-fi 8-bit delay, 10 ms – 2 s (a clock division when CLOCK is patched); AMOUNT = mix + feedback. Turning TIME while it plays warps the pitch like tape |
| | XOR: cross-mod between the channels; TIME picks XOR / AND / OR / ring / minus, AMOUNT crossfades into it |
| | BIT: TIME = sample-and-hold (1–32 samples), AMOUNT = bits (8 → 1) |
| | XOR + BIT, filter (FLT): resonant low-pass; TIME = cutoff (30 Hz – 16 kHz), AMOUNT = resonance |
| | DLY + XOR, low pass gate (LPG): AMOUNT = how far open (5 V on its CV opens it fully), TIME = decay (20 ms – 4 s). A trigger or gate into its CV plucks it, and a gate holds it open (v2.0.1 and older: RESET plucks it instead). TIME fully down = a plain VCA |
| **RESET** | Rising edge: `t` = 0 on both channels |
| **CLOCK** | Sets the delay time from the clock period. VCV only for now, **Clock sync** in the context menu: **Split** = CLOCK runs the rhythm (2048 of `t` per pulse, so 16th notes suit most equations) and PITCH the tone; **Octaves** = `t` runs in step with the clock, and PITCH moves it in octaves (SPREAD's Detune does nothing). When the clock stops, the pattern holds its place; unplugged, it runs free |
| **OUT A / OUT B** | ±5 V. DC removed (menu option); the hardware output is DC-coupled, so its firmware does the same |

Context menu: equation set (GlitchStorm, our own 16 originals, or custom from the editor); effects kept on; SPREAD mode; where CVs go in free mode (both channels or A only); DC removal.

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
