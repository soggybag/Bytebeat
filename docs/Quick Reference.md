# Bytebeat: quick reference

A 12 HP, two-channel bytebeat module synth: two sets of 16 equations generate raw 8-bit sound. Two channels run linked or free. Five FX: delay, cross-mod, bitcrush, filter and low pass gate, one at a time or several together. And CV control over everything.

## Bytebeat

Bytebeat is a type of algorithmically generated music made by evaluating a mathematical expression at audio rate. The sounds are reminiscent of 8-bit video games. The sounds are often glitchy, but also rhythmic and surprising. 

This module runs two bytebeat algorithms  which are output at OUT A and OUT B. 

## Knobs

These controls apply to both channels when linked or only to the selected channel. When a control is out of sync with the currently selected channel the control value will not change until the knob is rotated past the current value. 

| Knob        | Does                                                                    | CV input                        |
|-------------|-------------------------------------------------------------------------|---------------------------------|
| **ALGO**    | Equation 0–15, shown in binary on the four ALGO LEDs (8 at the top)     | ±5 V                            |
| **PITCH**   | How fast `t` runs: 256 Hz to 32.8 kHz                                   | (roughly) 1 V/oct on top (±5 V) |
| **A, B, C** | The equation variables, each scaled to that equation's own useful range | ±5 V = ±50 %                    |
| **SPREAD**  | Linked mode: how far channel B departs from A                           | ±5 V = ±50 %                    |
| **TIME**    | The effect's first control (see Effects)                                | ±5 V = ±50 %                    |
| **AMOUNT**  | The effect's second control (see Effects)                               | ±5 V = ±50 %                    |


## Buttons and LEDs

| Control          | Does                                                                                                                                                                                  |
|------------------|---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| **LINK**         | Tap: linked ↔ free. Going free, both channels start from the current knob positions                                                                                                   |
| **A/B**          | Free mode: which channel the knobs edit. Linked mode: See Spread                                                                                                                      |
| **STATUS** light | Blue = editing A, red = editing B, purple = linked. **Blinks** until each knob passes the channel's stored value (pickup), so switching doesn't cause controls to "jump".             |
| **FX**           | Tap: next effect. Hold: keep the effect on. The DLY / XOR / BIT lights show which (see Effects) |

## Equation sets

There are two sets of 16, plus one of your own. Hold **A/B** while powering up to step to the next set: STATUS flashes blue for GlitchStorm, red for Originals, purple for custom equations (if you've loaded some). A new module starts with Originals, in VCV too. A file you've just loaded is chosen for you. In VCV it's in the right-click menu.

**GlitchStorm:** the classic set, noisy and unpredictable. **Originals:** made for this module, more rhythmic and in tune:

| ALGO | Name | Sound | A | B | C |
|---|---|---|---|---|---|
| 0 | **Plucks** | Arpeggio of plucked notes | Step length | Stride | Notes in the loop |
| 1 | **Bit count** | Melody that repeats inside itself | Step length | Interval | How fast the tone moves |
| 2 | **Gray** | Melody that changes a little at a time | Step length | Range of notes | Lowest note |
| 3 | **Drums** | Kick, hats and bass | Beat length | Hat pattern | Bass line |
| 4 | **Chords** | Three voices fading in and out | Chord (8) | Speed | Speed of the third voice |
| 5 | **Ratchet** | Steps that stutter 1, 2, 4 or 8 times | Step length | Pattern | Pitch |
| 6 | **Swarm** | Detuned, breathing drone | Pitch | Breathing speed | Detune |
| 7 | **Sync** | Tearing hard-sync sweep | Pitch | Sweep speed | Depth |
| 8 | **Talker** | A buzz that seems to speak | Pitch | Syllable length | Pattern |
| 9 | **Euclid** | Notes spread evenly around a loop | Step length | Hits | Steps |
| 10 | **Chirps** | Bird calls | Sweep (left = wilder) | Step length | Steps in the loop |
| 11 | **Gamelan** | Melody on metal bells | Step length | Melody | How metallic |
| 12 | **Arcade** | Zaps, jumps, sirens and coins | Bend | Step length | Which game |
| 13 | **Drawbars** | Organ | Step length | Drawbars (31 mixes) | Melody |
| 14 | **Tape chop** | A tune cut up and reversed | Piece length | The cut | Tone |
| 15 | **Strum** | Strummed chords | Chord length | Which chords | How slow the strum |

### Your own equations

Write equations, or change these, on the [equation editor page](https://soggybag.github.io/Bytebeat/). [Writing bytebeat equations](Writing%20Equations.md) explains what each operator does to the sound, and how to write tunes and rhythms as text, such as `play("c3 e3 g3", t >> 11)`. It plays them as you type and makes a `.uf2` file for the module:

1. Turn the rack off. Hold BOOTSEL on the Pico while plugging its USB cable into a computer.
2. Drag the file onto the RP2350 drive that appears.
3. Unplug USB and turn the rack on. STATUS flashes purple and your equations play.

**Save this set** and **Save equation** keep your work in the page's library, in that browser only. **Copy link** makes a link that lets anyone hear, change and save your equation or set.

A new file replaces the last one. The built-in sets, calibration and firmware stay as they are.

## SPREAD modes (linked: press A/B)

When LINKED mode is on (LINK LED shows purple) pressing A/B changes the SPREAD mode. The current mode is indicated by the algorithm LEDs for 1.5s. 

| Light | Mode | Channel B is… |
|---|---|---|
| ALGO 8 | **Offset** | A with `t` shifted: echo and stereo width |
| ALGO 4 | **Detune** | A running at a slightly different speed: tuning drift and phasing |
| ALGO 2 | **Vars** | A with A / B / C shifted |
| ALGO 1 | **Neighbour** | the next equation |

## Effects (FX)

### The basics

**Tap FX** to step through the effects, then shape the one you're on with **TIME** and **AMOUNT**. All three lights dark means no effect. Labels above the lights are for one light, and labels below are for the two lights beside them. (Panels marked v0.1 don't have LPG and FLT printed. With firmware v2.0.0, the gate lights DLY + BIT.)

| Lights | Effect | TIME | AMOUNT |
|---|---|---|---|
| all dark | **Off** | – | – |
| BIT | **Bitcrush** | Sample-and-hold, 1–32 samples | Bits, 8 down to 1 |
| XOR | **Cross-mod** of A and B | Type: XOR / AND / OR / ring / minus | Crossfade into the cross-mod |
| XOR + BIT (**FLT**) | **Filter** (low-pass) | Cutoff, 30 Hz – 16 kHz | Resonance |
| DLY | **Delay** | 10 ms – 2 s; a clock division when CLOCK is patched | Mix and feedback |
| DLY + XOR (**LPG**) | **Low pass gate** | Decay, 20 ms – 4 s; fully CCW = plain VCA | How far open |

- **Bitcrush** makes the sound rougher. It's clean with both knobs fully CCW.
- **Cross-mod** combines the two channels into new patterns. It needs A and B to differ: turn SPREAD up, or use free mode.
- **Filter** tames harsh equations. Start with TIME fully CW and turn it down. Add AMOUNT for a resonant sweep.
- **Delay** is a lo-fi 8-bit echo that gets grainier with each repeat. Turning TIME bends the pitch like tape.
- **Low pass gate** opens and closes the sound, getting darker as it gets quieter, like a plucked string.
  - With AMOUNT fully CCW it is **silent** until something opens it.
  - A gate into **RESET** plucks it, and TIME sets how long the note rings.
  - An envelope into the **AMOUNT** jack opens it: 5 V is fully open.
  - With TIME fully CCW it's a plain VCA, and RESET doesn't pluck it.

### Advanced: more than one effect

**Hold FX** (about half a second, until the lights go out briefly) to keep the current effect on. Then tap to another effect and both play. Hold FX again on a kept effect to release it. Hold FX on Off to release them all.

| Lights | Meaning |
|---|---|
| Steady | Selected. It goes off when you tap to the next effect |
| Short wink every second | Kept on |
| Fast blink | Kept on, and TIME or AMOUNT hasn't reached its stored setting: turn the knob past it |

- TIME, AMOUNT and their CV jacks control only the **selected** effect. Kept effects hold their own settings. If an envelope is opening the low pass gate, leave the gate selected.
- Selecting Off doesn't stop the effects you've kept on.
- The order is always cross-mod → bitcrush → filter → low pass gate → delay, so echoes ring on after the gate closes.
- Kept effects and their settings are saved with everything else.

## Jacks

Pitch tracks roughly V/Oct but due to the nature of bytebeat algorithms pitches can't be guaranteed to track accurately. 

| Jack | Level | Does |
|---|---|---|
| **ALGO, A, B, C, SPREAD, TIME, AMOUNT** | ±10 V | CV, added to the knob value |
| **PITCH** | ±5 V, 1 V/oct | Added to PITCH |
| **RESET** | gate, high above ~2.4 V | Rising edge: `t` = 0 on both channels. Also plucks the low pass gate |
| **CLOCK** | gate | Sets the delay time from the clock period. Custom equations that use `clk` count its pulses |
| **OUT A, OUT B** | ±5 V | Audio. DC is removed by default (see Hidden settings) |

## Hidden settings

| Gesture | Does |
|---|---|
| **Hold A/B 1 s** (free mode) | CVs go to both channels ↔ A only. STATUS flashes purple = both, red = A only |
| **Hold LINK at power-up** | DC removal on / off. STATUS flashes green = on, red = off |
| **Hold A/B at power-up** | Next equation set: GlitchStorm → Originals → your custom equations, if loaded. STATUS flashes blue, red or purple |
| **Hold FX at power-up** | Calibration. ALGO lights blink: unpatch every CV and press A/B. FX lights blink: patch exactly +2.000 V into PITCH and press A/B. All lights on: **A** knob = brightness, **B** knob = STATUS colour balance, then press A/B. FX skips a step |

Settings are saved 3 s after the last change and come back at power-up.

## Patch ideas

- **Stereo Patch:** linked, SPREAD mode Offset, SPREAD at a quarter: OUT A and OUT B to left and right.
- **Melodic bytebeat:** a sequencer into PITCH; RESET from the same sequencer's gate restarts the pattern on every note. Try RESET at the end of a measure.
- **Tape warp:** DLY, AMOUNT at noon, then turn TIME slowly. Try a slow CV into TIME. 
- **Two-voice duet:** free mode, a different ALGO on each channel. Try XOR with AMOUNT halfway.
- **Crunch:** BIT, AMOUNT up for fewer bits, an LFO into TIME.
- **Filter sweep:** filter (XOR + BIT), AMOUNT past noon, a slow LFO into TIME.
- **Plucked notes:** low pass gate (DLY + XOR), AMOUNT fully CCW, TIME at a third. A sequencer's pitch into PITCH and its gate into RESET.
- **Plucks with echo:** set up the delay and hold FX to keep it on, then tap to the low pass gate and patch as above.
- **Random equations:** a slow random CV into ALGO. Try sequencer or sample and hold into ALGO CV. 

## Power and updates

- Power: Eurorack ±12 V, 10-pin header, red stripe to −12 V.
- **Firmware Update:** switch the rack off, hold **BOOTSEL** on the Pico (on the back), plug in USB, and drag `bytebeat.uf2` onto the `RP2350` drive.
