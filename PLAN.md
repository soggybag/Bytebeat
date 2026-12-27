# Bytebeat (working name): Project Plan

A two-channel bytebeat Eurorack module in the spirit of GlitchStorm, built on the Raspberry Pi Pico 2 (RP2350). Draft, 2026-12-01: the open questions at the end decide the details.

## 1. Idea

- Each channel runs a **bytebeat equation**: an integer expression of `t` and three variables, whose low 8 bits are the sample. GlitchStorm's `equations.h` is the starting library.
- **PITCH** sets how fast `t` advances (the sample rate), so it changes pitch and tempo together, as GlitchStorm's RATE does.
- **Two channels, linked or free** (see section 3). Linked is the default: one set of controls drives both, and B is a variation of A.
- **Effects** after the equations (section 4): a lo-fi delay first, then cheap digital effects that suit 8-bit sound.
- Eurorack standard (Doepfer / hardwarebook): CV inputs 100k and ±5 V, outputs ±5 V through 1k, gates about +3 V.

## 2. Why a Pico 2

- Bytebeat is integer math at 8–48 kHz and 8 bits. One RP2350 core runs it with room to spare; the second core takes the effects and the UI. A Daisy Seed (24-bit codec, float DSP) is overkill.
- **Audio out: PWM.** Two PWM slices give 8-bit samples on a ~490 kHz carrier (150 MHz / 256 / 1.2), which is bytebeat's native resolution. Then a 2-pole RC filter (~16 kHz) and an op-amp to ±5 V, AC coupled, 1k out. Upgrade path if PWM is too noisy: an MCP4822 dual 12-bit SPI DAC (needed anyway if the effects want more than 8 bits).
- **CV in:** the Pico brings out 3 ADC pins. As on CVSpeak: two 74HC4051 muxes (16 channels) for the knobs and slow CVs, the 3V3A LDO as the ADC reference, and PITCH CV on a direct ADC pin for speed and accuracy.
- **Reuse from CVSpeak:** power (±12 V header, Schottkys, buck to 5 V into VSYS, 3V3A LDO), CV input stages, gate inputs, the Pico 2 socket footprint, the panel and board scripts, and the UF2 workflow.
- Later, for a product: chip-down RP2350 (JLC assembled, no module on headers).

## 3. Channels: linked or free

A **LINK button with an LED** (a latching toggle switch also works; a button can also hold a "shift" function). Options for what the controls do:

| | Linked (LED on) | Free (LED off) |
|---|---|---|
| ALGO, A, B, C, PITCH | Drive both channels | Drive the channel being edited |
| Channel B | Follows A, changed by **SPREAD** | Its own settings, kept from when it was last edited |
| SPREAD knob | How far B departs from A | — (or a second function, e.g. B's FX send) |

**What SPREAD could do in linked mode** (pick one, or make it a menu setting):
- **Offset t:** B = the same equation at `t + n`. A phase or echo between the channels; small values give stereo width.
- **Variable shift:** B uses A, B, C nudged by SPREAD. Related but different patterns.
- **Neighbour equation:** B runs equation ALGO + SPREAD.
- **Detune:** B's `t` runs slightly faster or slower. The patterns drift apart and come back together.

**Editing two free channels without doubling the panel:** in free mode, a second press of LINK (or a hold) toggles **EDIT A / EDIT B**, shown by a two-colour LED. The knobs use **pickup**: after switching, a knob does nothing until it passes the stored value, so the other channel doesn't jump. CV inputs go to both channels, or to A only (a menu setting).
Alternative: two full sets of knobs and CV, at about 16–18 HP.

## 4. Effects

The Pico 2 has 520 KB of RAM. At 8 bits and 16 kHz that's about 30 s of delay memory, so a lo-fi delay is cheap. Candidates, roughly in order of interest:

| Effect | What it does | Bytebeat angle |
|---|---|---|
| **Lo-fi delay** | 8-bit buffer, TIME and FEEDBACK. Changing TIME while sounding warps the pitch like tape | TIME can lock to the equation's own cycle (a power of two of `t`), so echoes land on the beat |
| **Beat repeat / stutter** | A gate (or button) loops the last slice of the buffer; the slice length is a division of the pattern | Classic glitch fills; clocked by the CLOCK input |
| **Bitcrush / decimate** | Fewer bits, lower sample rate (sample and hold) | Cheap; extends the 8-bit sound down to 1-bit |
| **Cross-mod A × B** | Combine the channels: XOR, AND, OR, ring mod (multiply), minus | The most "bytebeat" effect: logic between two patterns makes a third |
| **Digital filter** | A state-variable low-pass with resonance on each output | Tames the harsh equations; a resonant sweep is a classic bytebeat move |
| **Reverse** | Plays the delay buffer backwards | Pairs with beat repeat |
| **Wavefold / overdrive** | Fold or clip before the output | Cheap, but 8-bit is already harsh |

Suggested v0: **lo-fi delay** (TIME, FEEDBACK, MIX) and **cross-mod** as a LINK-mode option. Beat repeat and filter come next if the CPU and panel allow. Every effect is easy to try in software first; a menu or an FX mode button can pick the effect, with one or two FX knobs.

## 5. Panel I/O draft (about 10–12 HP)

- **Knobs:** ALGO, A, B, C, PITCH, SPREAD, FX TIME, FX AMOUNT (8)
- **CV in:** ALGO, A, B, C, PITCH (exponential), FX (6)
- **Gates in:** RESET (`t` = 0, like GlitchStorm's MODE) and CLOCK (syncs the delay time and beat repeat; maybe steps `t`)
- **Buttons:** LINK (with LED; second press = EDIT A/B in free mode), FX (picks the effect, or hold = stutter)
- **Outputs:** OUT A, OUT B; maybe a CLOCK or PATTERN out (a trigger when `t` wraps a bar)
- **LEDs:** LINK / EDIT, and the current equation number in binary as on GlitchStorm, or a small OLED
- **Mux budget:** 8 knobs + 5 CVs + 2 buttons = 15 of the 16 mux channels; PITCH CV on its own ADC pin.

**OLED or not?** An OLED (as on CVSpeak) shows the equation, the variables and the FX settings, and makes free mode clear. Without one, 4 LEDs show the equation as on GlitchStorm. Decide after trying the controls on the breadboard.

## 6. Phases

1. **Breadboard v0:** Pico 2 (the CVSpeak breadboard one), 2 PWM pins with RC filters into headphones or an amp, 4 pots straight on the ADC pins. Port `equations.h`, run two channels, measure the CPU load of the heavy equations at 16–48 kHz.
2. **Firmware v0:** link / free and SPREAD, then the lo-fi delay and cross-mod. Decide the controls by playing.
3. **CV inputs:** the CVSpeak mux and input stages on the breadboard; PITCH CV tracking test (exponential, maybe V/oct).
4. **Schematic and board:** reuse CVSpeak blocks; 10–12 HP; panel from a `make_panel.py`-style table.
5. **Maybe a VCV Rack version** with a shared core, as CVSpeak does: a fast way to try the controls and effects before hardware.

## 6a. Status

- **2026-12-01: VCV prototype v0 built** (README.md): shared core in `dsp/` (16 GlitchStorm equations, safe 32-bit port; engine with linked / free channels, pickup, 4 SPREAD modes, delay / cross-mod / bitcrush), 12 HP panel from `tools/make_panel.py`, tests (also under sanitizers), `make render`.
- Decided for v0 (all still open to change after playing): LINK = lit button; free mode = shared knobs + A/B button with pickup; SPREAD mode in the context menu; LEDs (binary equation) instead of an OLED; SPREAD and TIME CV jacks added (8 CV inputs).
- **2026-12-09: hardware v0.1 designed** (`hardware/`, see `hardware/docs/Hardware Decisions.md` and `Pin map.md`): Pico 2 on the back, MCP4822 DAC (not PWM) into ±5 V DC-coupled outputs, CVSpeak's power / mux / CV / gate blocks, 4-layer board routed (DRC clean apart from accepted courtyard overlaps, parity clean), front panel with holes checked against the board, JLC files in `hardware/production/`. Panel changed for real parts: plain buttons, one red/green STATUS LED (replaces the lit LINK and A/B buttons), ALGO LEDs in a vertical column. Not ordered yet (MCP4822 = LCSC C16040). **Pico firmware:** hardware test written 2026-12-09 (`firmware/`, `make firmware-hwtest`, bring-up steps in `firmware/README.md`); module firmware written the same day (`make firmware`: dsp/ engine at 40 kHz, flash settings, calibration, panel gestures for the VCV menu options). Neither has run on hardware. Board fix 2026-12-09: CV jacks J1–J8 now have TN to GND (unpatched inputs read 0 V, not +1.5 V); fab files regenerated.
- **2026-12-09: board v0.1 ordered** from JLCPCB (main board + front panel). Tag `hw-v0.1`, archive in `archive/hw-v0.1/` (schematic and board PDFs, iBOM, parts list, the exact fab files). Next: bring-up with `firmware/README.md`, then the module firmware on hardware.

## 6b. Effects: keep it simple (to decide after a longer test)

2026-12-26: five effects in binary on the three FX lights, tap = next, hold = keep on. It works on the module, but the user finds it may be **too complicated or confusing**. The goal: the basic features are easy to reach, and the extras are there for people who want them.

What may confuse people:
- Binary lights: two lights together mean a third effect, and the panel doesn't say so.
- Tapping passes through every effect, including the gate, which is silent with AMOUNT down.
- Three light patterns (steady, wink, fast blink), and pickup on the FX knobs.
- "Off" doesn't stop kept effects.
- The TIME / AMOUNT jacks move to whichever effect is selected.

Ideas:
1. **Basic / advanced setting** (suggested). Basic is the default: tap steps Off → DLY → XOR → BIT, one light each, as printed. Advanced adds the filter, the gate and hold. Switched by a power-up gesture (e.g. hold A/B) and saved; a menu item in VCV.
2. No setting: tap steps through the printed three only; a hidden gesture (e.g. hold LINK + tap FX) reaches the others.
3. Fewer light patterns: show "kept" only while FX is pressed.
4. Make the gate harder to mistake for a fault: open it fully when it's selected with AMOUNT down and nothing has plucked it yet.
5. Next panel revision: a light and a label for each effect.

To check in the longer test: which effects get used, whether stacking gets used, how often the gate's silence or the light patterns confuse, and the CPU load (`make firmware-bench`; measured 2026-12-27, see the build log).

## 7. Open questions

1. LINK: a **button with an LED** (can double as EDIT A/B and shift) or a **toggle switch** (the state is visible at a glance)?
2. In free mode: shared knobs with EDIT A/B and pickup, or two full sets of controls (wider panel)?
3. Which SPREAD behaviour: offset `t`, shifted variables, neighbour equation or detune? Or a menu choice?
4. Effects: lo-fi delay plus cross-mod for v0? Which next: beat repeat, filter, bitcrush?
5. OLED, or LEDs only?
6. PITCH CV: exponential "feel" only, or calibrated V/oct? (Many equations aren't tonal, so V/oct is approximate on them.)
7. Width target: 10, 12 or 14 HP?
8. A VCV Rack version first, as with CVSpeak, or straight to the breadboard?
