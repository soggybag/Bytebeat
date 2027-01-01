# Bytebeat hardware decisions

## 2026-12-09: v0.1 design

Goal: a board ready for JLC that works first time. Wherever possible the blocks are copies of CVSpeak v0.1 (ordered 2026-12-09) and Palimpsest v0.2 (built and tested), so the new circuitry is small: the DAC and its output stage.

### Choices (with the user)

- **Audio: MCP4822 dual 12-bit SPI DAC** instead of PWM. PWM would carry the Pico's 3.3 V supply noise and its carrier needs a steep filter; the MCP4822 has its own 2.048 V reference and runs from the clean 3V3A. 12 bits also leave headroom for the effects (delay mix, crossfades) beyond 8-bit samples.
- **LEDs beside plain buttons**, not lit buttons: the same 12 mm DAIER buttons and 3 mm LEDs as CVSpeak.
- **Order as soon as the design passes review**, in parallel with CVSpeak bring-up. The shared blocks (power, mux, CV inputs, gates) are therefore not yet bench-proven on CVSpeak's board; they are proven on Palimpsest v0.2.

### Panel (12 HP) reworked for real parts

The VCV panel (2026-12-01) put the 4 ALGO LEDs 3 mm apart and used lit buttons. `tools/make_panel.py` now holds a layout that fits the real footprints, and the VCV panel follows it:

- Three pot rows at y 18 / 35.5 / 53.5. The Pico 2 lies **across the back**, its pin rows at y 28.28 and 46.06, in the gaps between the pot courtyards, so no front body sits on a socket pin. USB at the left edge.
- **ALGO LEDs:** a vertical column of four between ALGO and PITCH (8 at the top), 4.0 mm apart. Their courtyards overlap (accepted: the 3 mm LEDs' 3.8 mm rims clear by 0.2 mm; panel web between holes 0.8 mm).
- **FX LEDs** DLY / XOR / BIT in a row left of TIME, labelled above. Panel v0.2 (2026-12-28) adds LPG (DLY + XOR) and FLT (XOR + BIT) below, between the two lights each one uses. The gate's lights moved from DLY + BIT to make that possible.
- **Buttons** FX, LINK, A/B in one row; one **red/green STATUS LED** between LINK and A/B replaces the two lit buttons: green = editing A, red = editing B, both (amber) = linked. VCV already showed exactly this on the A/B light, so the LINK light was redundant.
- Jacks: 3 rows of 4, 13.5 mm apart (as CVSpeak): ALGO A B C CV / PITCH SPREAD TIME AMOUNT CV / RESET CLOCK OUT A OUT B.
- Power header on the back with its pins in the gap between the 2nd and 3rd jack columns (pins at x 29.23 / 31.77; jack courtyards end at 28.24 and start at 32.76).

### Circuit

- **Power:** CVSpeak's block unchanged (1N5819WS per rail, AP63205 buck to 5 V, Schottky to VSYS, TPS7A2033 3V3A LDO).
- **DAC:** MCP4822-E/SN on 3V3A, 100n + 10u (datasheet §3.1). Pinout checked against Microchip DS20002249B Table 3-1: 1 VDD, 2 ~CS, 3 SCK, 4 SDI, 5 ~LDAC, 6 VOUTB, 7 VSS, 8 VOUTA. Gain must be 1× on 3.3 V (2× needs VDD above 4.096 V). Load ≥ 5 kΩ: the output stage's 20k input is fine.
- **Output stage:** inverting, 20k / 100k (×−5), + input at OUT_BIAS = 3V3A × 12k / 45k = 0.88 V (filtered 1u). Output = 5.28 − 5 × Vdac: +5.28 .. −4.96 V, 0 V at code 2112. DC-coupled, so the firmware decides about DC removal (as the VCV menu option). All Basic resistor values; no trimmer.
- **CV inputs:** CVSpeak's stage (100k / 12k, CV_BIAS 1.50 V): ±10 V → 2.88..0.48 V, BAT54S clamps. PITCH: 100k / 33k 1 % with VOCT_BIAS 1.24 V on its own ADC pin, calibrated.
- **CV jacks normalled to ground (fixed 2026-12-09, before ordering):** each CV jack's TN lug (J1–J8) goes to GND, so an unpatched input reads a true 0 V. Left open (as first drawn, copied from CVSpeak), no current flows in the 100k and the inverting stage sits at its bias: the firmware would read **+1.5 V** on every unpatched CV and PITCH would be offset. TN is a through-hole pad, so it joins the In1 ground plane with no new tracks. Found while writing the firmware's calibration. The gate jacks (a floating input is simply off) and the outputs keep TN open. CVSpeak had the same flaw and was fixed in its own session.
- **Gates:** Palimpsest / CVSpeak NPN inverters (threshold about 2.4 V).
- **Op-amps:** three TL074 (one part type): U3 four CVs, U4 three CVs + PITCH, U5 the two outputs (units 3 / 4 followers to ground).
- **Buttons** on direct GPIO with 10k pull-ups (there are enough pins; no mux delay). **LEDs** GPIO → 1k → LED, about 1.3 mA.
- **STATUS LED:** 3 mm red/green, three leads, common cathode in the middle (KiCad LED_Dual_AKA: 1 green anode, 2 cathode, 3 red anode). The firmware can swap the colours if a part has its anodes the other way round, but a common-anode part will not work.

### Board

- 4 layers as CVSpeak (In1 solid GND, In2 signals + GND pour), JLC assembles every SMD part on the back. 57.8 × 107.5 mm. About $25 of the JLC PCB price is the 4-layer engineering fee; a 2-layer re-route could be tried later for cost.
- Board ID on the back silk, top strip: BYTEBEAT v0.1 / Super-Freq.com.
- Routing (2026-12-09): `scripts/route.py` (Freerouting, In1 = GND plane) got all but one net. RV6's (C knob) pins were boxed in by the DAC SPI lines and Freerouting would not route POT_C, so its two ends were escaped to vias by hand and `scripts/maze_route.py` (a small A* router over the whole board) joined them: 17 segments, 4 vias, locked. Result: 0 unconnected, 0 clearance, parity clean; remaining DRC = 11 courtyard overlaps + 18 PTH-in-courtyard (accepted, listed in `make_fab.py` KNOWN), silk warnings from the silk pass (16 references touch a pad or silk; JLC clips silk off pads).
- Fab (`scripts/make_fab.py`): 103 JLC placements, all on the back, 20 BOM lines; 33 hand-fit parts (jacks, pots, buttons, LEDs, Pico sockets, power header) in `production/Bytebeat_hand_solder.csv`. Front panel: `scripts/build_panel.py` → `Front-Panel/production/Front-Panel.zip`, 31 holes + 4 rail slots as NPTH (the fix CVSpeak's panel needed), every hole within 0.000 mm of its part.

### To check before ordering

- MCP4822-E/SN = **LCSC C16040** (2026-12-09, from the user; SOIC-8, JLC Extended part, so one extended-part fee). In U2's LCSC field and `_tools/jlc_rotations.json` (as the standard SOIC-8 package, same as C192421); the CPL gives it the same correction as the other SOICs. Still glance at U2's pin 1 in JLC's preview.
- STATUS LED part: confirm common cathode, middle lead.

## Before ordering the next board (v0.2)

**Pico 2 stays for V2 (2026-12-29).** The RP2350 won't move onto the main board: at 5 to 50 boards it would save at most about $3 per module (estimate), and it adds layout risk to a board that works. A socketed Pico is also a $5 swap if it fails. Look at it again if there's enough demand to manufacture the module (50 or more), or for USB on the front panel; then design the chip section once for both Bytebeat and CVSpeak.

- [ ] **Confirm the schematic edits of 2026-12-18** (commit `c8cef6d`). D_LED8 (STATUS), its ground symbol, the LED_GREEN label and a few wires were moved by hand and the file was saved in KiCad 10; nobody remembers doing it. On 2026-12-26 the parts and connections matched the ordered v0.1 (`hw-v0.1`) exactly. Look at the area around D_LED8, snap it back to the grid (5 off-grid ERC warnings), then run ERC.
- [ ] **Update PCB from Schematic** should report no unexpected changes, then run DRC.
- [ ] **Version:** the front panel already says v0.2 (new LPG / FLT labels; the holes are the same). Change the main board's silkscreen and schematic to match.
- [ ] Don't rerun `scripts/build_sch.py` without carrying hand edits into it: it overwrites the schematic.
- [x] **STATUS LED stays 3 mm** (2026-12-26): keep the 3 mm footprint and panel hole. 3 mm parts are ordered; the 5 mm one in unit 1 was only what was on hand.
- [ ] **Check the 3 mm LEDs when they arrive:** red/green, common cathode, cathode on the middle lead. Test one before soldering.
