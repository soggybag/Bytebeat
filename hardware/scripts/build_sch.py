"""Bytebeat schematic, v0.1 (2026-12-09). Plain python3, from the hardware folder:
   python3 scripts/make_symbols.py && python3 scripts/build_sch.py      -> Bytebeat.kicad_sch
One A1 sheet; blocks are joined by net labels. Pin map: docs/Pin map.md. Decisions: docs/Hardware Decisions.md.
The helpers (sch.py, sx.py, lib.py) and the power, Pico, CV input, gate and mux blocks come from CVSpeak.

References follow the panel (tools/make_panel.py, through scripts/panel_layout.py):
  J1-J4 ALGO A B C CV, J5 PITCH, J6 SPREAD, J7 TIME, J8 AMOUNT, J9 RESET, J10 CLOCK, J11 OUT A, J12 OUT B, J13 power
  RV1-8 ALGO PITCH SPREAD A B C TIME AMOUNT; SW1 FX, SW2 LINK, SW3 A/B
  D_LED1-4 ALGO 8 4 2 1, D_LED5-7 DLY XOR BIT, D_LED8 STATUS (red / green, common cathode)
  U1 Pico 2, U2 MCP4822, U3-U5 TL074, U6-U7 74HC4051, U8 buck, U9 3V3A LDO

Blocks
  POWER    Eurorack 2x5 (J13), 1N5819WS per rail, 10u + 100n per rail. AP63205 buck 12 V -> 5 V. 5 V -> Schottky -> Pico
           VSYS (USB can be plugged in at the same time). TPS7A2033 LDO 5 V -> 3V3A: DAC, pots, muxes, CV bias, ADC_VREF.
  PICO     U1 on 2x20 female headers, across the back. Every GPIO labelled with its pin-map net.
  DAC      MCP4822 on 3V3A, SPI0 (GP17 CS, GP18 SCK, GP19 SDI), LDAC on GP20 (both channels update together).
           Gain 1x (3.3 V supply): 0..2.048 V.
  OUT      Inverting, 20k in / 100k feedback (x-5), + input at OUT_BIAS = 3V3A x 12k / 45k = 0.88 V:
           Vout = 6 x 0.88 - 5 x Vdac = 5.28 .. -4.96 V; 0 V at code 2112 (firmware centres there). 1k out.
           DC-coupled: the firmware removes DC (as the VCV menu option).
  CV IN    ALGO A B C SPREAD TIME AMOUNT: CVSpeak's stage, 100k in / 12k feedback, Vout = 1.12 x CV_BIAS - 0.12 x Vin,
           CV_BIAS = 3V3A x 10k / 22k = 1.50 V: +-10 V -> 0.48..2.88 V, into mux B.
           PITCH: 100k / 33k (x-0.33), VOCT_BIAS = 3V3A x 12k / 32k = 1.24 V: +-5 V -> 3.3..0 V on its own ADC pin
           (GP26), two-point calibration in flash. 1k + BAT54S clamp on every stage.
  GATES    RESET, CLOCK: MMBT3904 inverter, 100k series / 33k to ground (threshold ~2.4 V), 1N4148W clamp, 10k pull-up.
  UI       Two 74HC4051 on 3V3A share MUX_S0-2. A: the 8 pots. B: the 7 CVs, 1 spare (100k to ground).
           Buttons FX, LINK, A/B: direct GPIO, 10k pull-up to 3V3, press = 0 V. LEDs: GPIO -> 1k -> LED (about 1.3 mA).
"""
import sys
sys.path.insert(0, 'scripts')
from sch import *
from lib import pins as libpins

OUT = sys.argv[1] if len(sys.argv) > 1 else 'Bytebeat.kicad_sch'
g = lambda n: round(n * 2.54, 3)
s = Sheet('Bytebeat', 'A1')
W = s.wire
P = s.P

FR = 'Resistor_SMD:R_0805_2012Metric_Pad1.20x1.40mm_HandSolder'
FC = 'Capacitor_SMD:C_0805_2012Metric_Pad1.18x1.45mm_HandSolder'
FJACK = 'Connector_Audio:Jack_3.5mm_QingPu_WQP-PJ398SM_Vertical_CircularHoles'
FPOT = 'Potentiometer_THT:Potentiometer_Alpha_RD901F-40-00D_Single_Vertical'
FBTN = 'Bytebeat:SW_Push_Round_D12mm_P5.00mm_DAIER_TSL-A064'
# LCSC numbers: all from CVSpeak v0.1 (ordered 2026-12-09, JLC BOM matched). Every resistor is a JLC Basic part.
LR = {'1k': 'C17513', '10k': 'C17414', '12k': 'C17444', '20k': 'C4328', '33k': 'C17633', '100k': 'C149504'}
LC = {'100n': 'C49678', '1u': 'C28323', '10u': 'C15850', '22u': 'C45783'}
_n = {}
def nx(p):
    _n[p] = _n.get(p, 0) + 1
    return f'{p}{_n[p]}'
def pw(kind, p, d=None): s.power(kind, p, d)
def lab(name, p, side='r'): s.label(name, p, side)
def stub(p, name, dx):
    q = (round(p[0] + dx, 3), p[1]); W(p, q); lab(name, q, 'r' if dx > 0 else 'l'); return q
def R(v, x, y, rot, text, d=''):
    r = nx('R'); s.part(r, 'Device', 'R', v, x, y, rot, fp=FR, lcsc=LR.get(v), desc=d, text=text); return r
def Rh(v, cx, y, text='t', d=''): return R(v, cx, y, 90, text, d)
def Rv(v, x, cy, text='r', d=''): return R(v, x, cy, 0, text, d)
def C(v, x, y, rot, text, d=''):
    c = nx('C'); s.part(c, 'Device', 'C', v, x, y, rot, fp=FC, lcsc=LC.get(v), desc=d, text=text); return c
def Ch(v, cx, y, text='t', d=''): return C(v, cx, y, 90, text, d)
def Cv(v, x, cy, text='r', d=''): return C(v, x, cy, 0, text, d)
def jack(ref, label, x, y, rot=0, mirror=None, text=None):
    s.part(ref, 'Connector_Audio', 'AudioJack2_SwitchT', label, x, y, rot, mirror=mirror, fp=FJACK,
           desc=f'Thonkiconn PJ398SM, panel: {label}', text=text or ((x, y - 8.89), (x, y - 6.35), None),
           extra={'Panel': label})
def gnd_right(p): W(p, (p[0] + 2.54, p[1])); pw('GND', (p[0] + 2.54, p[1]))
def gnd_left(p): W(p, (p[0] - 2.54, p[1])); pw('GND', (p[0] - 2.54, p[1]))
OPS = {'TL074': ('Package_SO:SOIC-14_3.9x8.7mm_P1.27mm', 'Quad JFET op-amp', 'C6963'),
       'OPA1678': ('Package_SO:SOIC-8_3.9x4.9mm_P1.27mm', 'Dual low-noise audio op-amp', 'C192421')}
UNITPINS = {'TL074': {1: ('3', '2', '1'), 2: ('5', '6', '7'), 3: ('10', '9', '8'), 4: ('12', '13', '14')},
            'OPA1678': {1: ('3', '2', '1'), 2: ('5', '6', '7')}}
def OP(ref, sym, unit, x, y):
    fp, d, lc = OPS[sym]
    s.part(ref, 'Amplifier_Operational', sym, sym, x, y, 0, unit=unit, fp=fp, lcsc=lc, desc=d, text='ic')
    pl, mi, ou = UNITPINS[sym][unit]
    return P(ref, pl), P(ref, mi), P(ref, ou)

# IC pins: a stub in the direction the pin faces (parts placed at rot 0, no mirror).
ANG = {}
def ic(ref, lib, name, value, x, y, **kw):
    s.part(ref, lib, name, value, x, y, 0, **kw)
    for num, lst in libpins(lib, name).items(): ANG[(ref, num)] = lst[0][3]
OUTWARD = {0: (-1, 0, 'left'), 180: (1, 0, 'right'), 90: (0, 1, 'down'), 270: (0, -1, 'up')}
POWER = ('+12V', '-12V', '+5V', '+3V3', '+3.3VA', 'GND')
def term(ref, num, net, length=5.08):
    p = P(ref, num); dx, dy, d = OUTWARD[int(ANG[(ref, num)])]
    if net is None: s.noconnect(p); return
    if net in POWER:
        q = (round(p[0] + dx * 2.54, 3), round(p[1] + dy * 2.54, 3)); W(p, q); pw(net, q, d); return q
    q = (round(p[0] + dx * length, 3), round(p[1] + dy * length, 3)); W(p, q)
    lab(net, q, 'l' if dx < 0 else 'r')
    return q

TITLE = {'title': 'Bytebeat - two-channel bytebeat, Pico 2 + MCP4822 (12 HP)', 'date': '2026-12-09', 'rev': '0.1',
         'company': 'Super-Freq.com',
         'comments': ['v0.1: power, CV, gate and mux blocks as CVSpeak v0.1; DAC and output stage new',
                      'Pin map: docs/Pin map.md; decisions: docs/Hardware Decisions.md',
                      'Generated by scripts/build_sch.py']}

# ---------------------------------------------------------------- POWER
s.box('POWER: Eurorack 2x5, reverse protection, 12 V -> 5 V buck, 5 V -> VSYS, 3V3A LDO', g(4), g(8), g(90), g(40))
J = (g(14), g(16))
s.part('J13', 'Connector_Generic', 'Conn_02x05_Odd_Even', 'EURO_PWR_2x5', J[0], J[1], 0,
       fp='Connector_IDC:IDC-Header_2x05_P2.54mm_Vertical', desc='Eurorack power, red stripe = pin 1 = -12 V',
       text=((J[0] + 1.27, J[1] - 10.16), (J[0] + 1.27, J[1] - 7.62), None))
xl, xr = J[0] - 7.62, J[0] + 10.16
for n in ('3', '5', '7'): W(P('J13', n), (xl, P('J13', n)[1]))
for n in ('4', '6', '8'): W(P('J13', n), (xr, P('J13', n)[1]))
W((xl, P('J13', '3')[1]), (xl, P('J13', '7')[1])); W((xr, P('J13', '4')[1]), (xr, P('J13', '8')[1]))
W((xl, J[1]), (xl - 2.54, J[1])); pw('GND', (xl - 2.54, J[1]), 'left')
W((xr, J[1]), (xr + 2.54, J[1])); pw('GND', (xr + 2.54, J[1]), 'right')
yn, yp = J[1] - 7.62, J[1] + 7.62
W(P('J13', '1'), (xl, P('J13', '1')[1]), (xl, yn)); W(P('J13', '2'), (xr, P('J13', '2')[1]), (xr, yn)); W((xl, yn), (xr, yn))
W(P('J13', '9'), (xl, P('J13', '9')[1]), (xl, yp)); W(P('J13', '10'), (xr, P('J13', '10')[1]), (xr, yp)); W((xl, yp), (xr, yp))
dx = g(22)
s.part('D1', 'Diode', '1N5819WS', '1N5819WS', dx, yn, 0, fp='Diode_SMD:D_SOD-323', lcsc='C191023', desc='-12 V reverse protection', text='t')
s.part('D2', 'Diode', '1N5819WS', '1N5819WS', dx, yp, 180, fp='Diode_SMD:D_SOD-323', lcsc='C191023', desc='+12 V reverse protection', text='b')
_n['D'] = 2
W((xr, yn), P('D1', '1')); W((xr, yp), P('D2', '2'))
x1, x2, xe = g(25), g(30), g(34)
W(P('D1', '2'), (xe, yn)); W(P('D2', '1'), (xe, yp))
for x, v in ((x1, '10u'), (x2, '100n')):
    Cv(v, x, yn + 3.81, 'l'); Cv(v, x, yp - 3.81, 'l')
    pw('GND', (x, J[1]), 'right')
pw('-12V', (xe, yn)); pw('+12V', (xe, yp))
pw('PWR_FLAG', (xe, yn), 'down'); pw('PWR_FLAG', (xe, yp), 'down'); pw('PWR_FLAG', (xl - 2.54, J[1]))  # GND
# buck
B = (g(52), g(16))
s.part('U8', 'Regulator_Switching', 'AP63205WU', 'AP63205WU', B[0], B[1], 0, fp='Package_TO_SOT_SMD:TSOT-23-6', lcsc='C2071056',
       desc='5 V 2 A sync buck, 1.1 MHz', text=((B[0], B[1] - 7.62), (B[0], B[1] - 5.33), None))
xin = B[0] - 12.7
W(P('U8', '3'), (xin, P('U8', '3')[1])); W(P('U8', '2'), (xin, P('U8', '2')[1])); W((xin, P('U8', '3')[1]), (xin, P('U8', '2')[1]))
W((xin, P('U8', '3')[1]), (xin, P('U8', '3')[1] - 2.54)); pw('+12V', (xin, P('U8', '3')[1] - 2.54))
xc = xin - 5.08
W((xin, P('U8', '3')[1]), (xc, P('U8', '3')[1])); Cv('10u', xc, P('U8', '3')[1] + 3.81, 'l', d='buck input, 25 V')
pw('GND', (xc, P('U8', '3')[1] + 7.62))
pw('GND', P('U8', '4'))
pw('+5V', P('U8', '1'), 'right')
ysw = P('U8', '5')[1]
xb = B[0] + 17.78
W(P('U8', '6'), (xb, P('U8', '6')[1]), (xb, B[1] + 7.62))
Ch('100n', xb + 3.81, B[1] + 7.62, 'b', d='bootstrap')
W((xb + 7.62, B[1] + 7.62), (xb + 7.62, ysw))
s.part('L1', 'Device', 'L', '4.7u', xb + 15.24, ysw, 90, fp='Inductor_SMD:L_Bourns-SRN4018', lcsc='C780206',
       desc='buck inductor, Bourns SRN4018-4R7M 1.9 A', text='t')
W(P('U8', '5'), P('L1', '1'))
xo = xb + 22.86
W(P('L1', '2'), (xo + 5.08, ysw))
pw('+5V', (xo, ysw))
W((xo + 5.08, ysw), (xo + 10.16, ysw)); pw('PWR_FLAG', (xo + 10.16, ysw))
Cv('22u', xo, ysw + 3.81, 'l', d='buck output'); Cv('22u', xo + 5.08, ysw + 3.81, 'r', d='buck output')
pw('GND', (xo, ysw + 7.62)); pw('GND', (xo + 5.08, ysw + 7.62))
# 5 V -> VSYS
VY = g(30)
pw('+5V', (g(10), VY))
d = nx('D')
s.part(d, 'Diode', '1N5819WS', '1N5819WS', g(14), VY, 180, fp='Diode_SMD:D_SOD-323', lcsc='C191023',
       desc='5 V -> Pico VSYS (USB can be plugged in too)', text='t')
W((g(10), VY), P(d, '2')); W(P(d, '1'), (g(20), VY)); lab('VSYS', (g(20), VY)); pw('PWR_FLAG', (g(18), VY))
# 3V3A LDO
LX, LY = g(44), g(32)
# TPS7A2033PDBVR (TI, 300 mA, 7 uVrms): same SOT-23-5 pinout as the LP5907 symbol used here
# (1 IN, 2 GND, 3 EN, 4 NC, 5 OUT). The LP5907MFX-3.3 (C80670) had 0 stock at LCSC on 2026-11-30.
s.part('U9', 'Regulator_Linear', 'LP5907MFX-3.3', 'TPS7A2033PDBVR', LX, LY, 0, fp='Package_TO_SOT_SMD:SOT-23-5', lcsc='C2862740',
       desc='3V3A low-noise LDO, TI TPS7A2033PDBVR, 300 mA, 7 uVrms', text=((LX, LY - 8.89), (LX, LY - 6.35), None))
pin_in, pin_en = P('U9', '1'), P('U9', '3')
xi = pin_in[0] - 5.08
W(pin_in, (xi, pin_in[1])); W(pin_en, (xi, pin_en[1])); W((xi, pin_in[1]), (xi, pin_en[1]))
W((xi, pin_in[1]), (xi, pin_in[1] - 2.54)); pw('+5V', (xi, pin_in[1] - 2.54))
W((xi, pin_in[1]), (xi - 5.08, pin_in[1])); Cv('1u', xi - 5.08, pin_in[1] + 3.81, 'l', d='LDO input'); pw('GND', (xi - 5.08, pin_in[1] + 7.62))
pw('GND', P('U9', '2')); s.noconnect(P('U9', '4'))
po = P('U9', '5')
W(po, (po[0] + 17.78, po[1])); pw('+3.3VA', (po[0] + 5.08, po[1]))
Cv('1u', po[0] + 10.16, po[1] + 3.81, 'r', d='LDO output (LP5907: 1u ceramic)'); pw('GND', (po[0] + 10.16, po[1] + 7.62))
Cv('10u', po[0] + 17.78, po[1] + 3.81, 'r', d='3V3A bulk'); pw('GND', (po[0] + 17.78, po[1] + 7.62))
s.text('Op-amps on +-12 V after the diodes. 3V3 comes from the Pico (its own buck-boost);\n'
       '3V3A (U9) is for the DAC, pots, muxes, CV and output bias and the Pico ADC_VREF.', g(6), g(39))

# ---------------------------------------------------------------- PICO 2
PX, PY = g(118), g(30)
s.box('PICO 2 U1 (2x20 female headers, across the back of the board)', g(94), g(8), g(142), g(56))
ic('U1', 'Bytebeat', 'Pico2', 'Pico 2', PX, PY, fp='Module:RaspberryPi_Pico_Common_THT',
   desc='Raspberry Pi Pico 2 (RP2350) on 2x20 female headers', text=((PX - 7.62, PY - 40.64), (PX + 7.62, PY - 40.64), None), bom=False)
PICO = {1: 'LED_ALGO8', 2: 'LED_ALGO4', 4: 'LED_ALGO2', 5: 'LED_ALGO1', 6: 'LED_DLY', 7: 'LED_XOR', 9: 'LED_BIT',
        10: 'LED_GREEN', 11: 'LED_RED', 12: 'GATE_RESET', 14: 'GATE_CLOCK', 15: 'BTN_FX', 16: 'MUX_S0', 17: 'MUX_S1',
        19: 'MUX_S2', 20: 'BTN_LINK', 21: 'BTN_EDIT', 22: 'DAC_CS', 24: 'DAC_SCK', 25: 'DAC_SDI', 26: 'DAC_LDAC',
        27: 'SPARE_21', 29: 'SPARE_22', 31: 'ADC_PITCH', 32: 'ADC_MUX_A', 34: 'ADC_MUX_B', 35: '+3.3VA', 36: '+3V3',
        33: 'GND', 3: 'GND', 39: 'VSYS', 30: 'RUN', 37: None, 40: None}
for n, net in PICO.items(): term('U1', str(n), net)
s.text('ADC_VREF from 3V3A (the module has 200R from its 3V3: harmless).\n'
       'RUN to a test pad (reset). 3V3_EN and VBUS unused.\n'
       'SPI0: GP17 CSn, GP18 SCK, GP19 TX -> MCP4822.', g(96), g(52))

# ---------------------------------------------------------------- DAC + OUTPUTS
s.box('DAC U2 (MCP4822, 3V3A, gain 1x: 0..2.048 V) and OUTPUTS (x-5 around 0.88 V: +-5 V, 1k out)', g(146), g(8), g(246), g(56))
DX, DY = g(160), g(26)
ic('U2', 'Analog_DAC', 'MCP4822', 'MCP4822', DX, DY, fp='Package_SO:SOIC-8_3.9x4.9mm_P1.27mm', lcsc='C16040',
   desc='Microchip MCP4822-E/SN, dual 12-bit SPI DAC, internal 2.048 V reference', text=((DX + 5.08, DY - 10.16), (DX + 5.08, DY - 7.62), None))
for n, net in (('1', '+3.3VA'), ('2', 'DAC_CS'), ('3', 'DAC_SCK'), ('4', 'DAC_SDI'), ('5', 'DAC_LDAC'), ('6', 'DAC_B'),
               ('7', 'GND'), ('8', 'DAC_A')):
    term('U2', n, net)
for k, v in enumerate(('100n', '10u')):                # MCP4822 datasheet 3.1: 0.1 uF ceramic + 10 uF
    x = g(152) + k * g(4)
    pw('+3.3VA', (x, g(40))); Cv(v, x, g(40) + 3.81, 'r', d='DAC supply decoupling'); pw('GND', (x, g(40) + 7.62))
# output bias: 3V3A x 12k / 45k = 0.88 V, filtered
x, y0 = g(172), g(38)
pw('+3.3VA', (x, y0)); Rv('33k', x, y0 + 3.81, 'l', d='output bias divider'); Rv('12k', x, y0 + 11.43, 'l', d='output bias divider')
pw('GND', (x, y0 + 15.24))
W((x, y0 + 7.62), (x + 7.62, y0 + 7.62), (x + 15.24, y0 + 7.62)); Cv('1u', x + 7.62, y0 + 11.43, 'r', d='output bias filter')
pw('GND', (x + 7.62, y0 + 15.24)); lab('OUT_BIAS', (x + 15.24, y0 + 7.62))
s.text('OUT_BIAS = 0.88 V', x - g(2), y0 + g(8.5))
for k, (unit, dac, jr, jl) in enumerate(((1, 'DAC_A', 'J11', 'OUT A'), (2, 'DAC_B', 'J12', 'OUT B'))):
    X, Y = g(214), g(20) + k * g(16)
    pl, mi, ou = OP('U5', 'TL074', unit, X, Y)
    W(pl, (X - 10.16, pl[1]), (X - 10.16, pl[1] - 2.54)); lab('OUT_BIAS', (X - 10.16, pl[1] - 2.54), 'l')
    lab(dac, (X - 27.94, Y + 2.54), 'l')
    rin = Rh('20k', X - 17.78, Y + 2.54, 'b', d='output stage input')
    W((X - 27.94, Y + 2.54), P(rin, '1')); W(P(rin, '2'), mi)
    rf = Rh('100k', X, Y + 7.62, 'b', d='output gain -5: 2.048 Vpp -> 10.24 Vpp')
    W((X - 10.16, mi[1]), (X - 10.16, Y + 7.62), P(rf, '1')); W(P(rf, '2'), (X + 10.16, Y + 7.62), (X + 10.16, Y))
    ro = Rh('1k', X + 15.24, Y, 't', d='output series R'); W(ou, P(ro, '1'))
    jack(jr, jl, X + 27.94, Y, rot=180, text=((X + 27.94, Y - 8.89), (X + 27.94, Y - 6.35), None))
    W(P(ro, '2'), P(jr, 'T')); s.noconnect(P(jr, 'TN'))
    p = P(jr, 'S'); gnd_left(p)
s.text('Vout = 6 x OUT_BIAS - 5 x Vdac: code 0 -> +5.28 V, 4095 -> -4.96 V, 0 V at code 2112.\n'
       'The firmware inverts and centres the samples, and removes DC (optional, as on VCV).', g(186), g(53))

# ---------------------------------------------------------------- CV INPUTS
s.box('CV INPUTS: +-10 V -> 2.88..0.48 V (inverting) into mux B; PITCH +-5 V (1 %, calibrated) to its own ADC pin',
      g(4), g(60), g(140), g(124))
x0, y0 = g(10), g(65)
for k, (top, bot, net, txt) in enumerate((('12k', '10k', 'CV_BIAS', 'CV_BIAS = 3V3A x 10k / 22k = 1.50 V'),
                                          ('20k', '12k', 'VOCT_BIAS', 'VOCT_BIAS = 3V3A x 12k / 32k = 1.24 V'))):
    x = x0 + k * g(30)
    pw('+3.3VA', (x, y0)); Rv(top, x, y0 + 3.81, 'l', d='bias divider'); Rv(bot, x, y0 + 11.43, 'l', d='bias divider')
    pw('GND', (x, y0 + 15.24))
    W((x, y0 + 7.62), (x + 7.62, y0 + 7.62), (x + 15.24, y0 + 7.62)); Cv('1u', x + 7.62, y0 + 11.43, 'r'); pw('GND', (x + 7.62, y0 + 15.24))
    lab(net, (x + 15.24, y0 + 7.62))
    s.text(txt, x - g(2), y0 + g(8.5))
CV = [('J1', 'ALGO', 'CV_ALGO', 'U3', 1), ('J2', 'A', 'CV_A', 'U3', 2), ('J3', 'B', 'CV_B', 'U3', 3),
      ('J4', 'C', 'CV_C', 'U3', 4), ('J6', 'SPREAD', 'CV_SPREAD', 'U4', 1), ('J7', 'TIME', 'CV_TIME', 'U4', 2),
      ('J8', 'AMOUNT', 'CV_AMOUNT', 'U4', 3), ('J5', 'PITCH', 'ADC_PITCH', 'U4', 4)]
for k, (jr, jl, net, u, unit) in enumerate(CV):
    X, Y = g(46) + (k // 4) * g(66), g(78) + (k % 4) * g(10)
    prec = net == 'ADC_PITCH'
    pl, mi, ou = OP(u, 'TL074', unit, X, Y)
    W(pl, (X - 10.16, pl[1]), (X - 10.16, pl[1] - 2.54)); lab('VOCT_BIAS' if prec else 'CV_BIAS', (X - 10.16, pl[1] - 2.54), 'l')
    jack(jr, jl, X - 35.56, Y + 2.54, mirror='x')
    rin = Rh('100k', X - 17.78, Y + 2.54, 'b', d='PITCH input, 1 % (calibrated)' if prec else 'CV input')
    W(P(jr, 'T'), P(rin, '1')); W(P(rin, '2'), mi)
    p = P(jr, 'S'); W(p, (p[0] + 2.54, p[1])); pw('GND', (p[0] + 2.54, p[1]))
    # TN to ground: unpatched, the jack's switch grounds the tip, so the input reads 0 V. Left open, the stage
    # would sit at its bias and read +1.5 V (found 2026-12-09, before ordering).
    p = P(jr, 'TN'); W(p, (p[0] + 2.54, p[1])); pw('GND', (p[0] + 2.54, p[1]))
    rf = Rh('33k' if prec else '12k', X, Y + 7.62, 'b', d='PITCH gain 0.33, 1 % (calibrated)' if prec else 'CV gain 0.12')
    W((X - 10.16, mi[1]), (X - 10.16, Y + 7.62), P(rf, '1')); W(P(rf, '2'), (X + 10.16, Y + 7.62), (X + 10.16, Y))
    ro = Rh('1k', X + 15.24, Y, 'b', d='ADC series / clamp R')
    W(ou, P(ro, '1'))
    A = (X + 22.86, Y)
    d = nx('D')
    s.part(d, 'Diode', 'BAT54S', 'BAT54S', A[0], Y - 5.08, 0, fp='Package_TO_SOT_SMD:SOT-23', lcsc='C19726', desc='clamp to 0..3V3A', text='t')
    W(P(ro, '2'), A, (X + 30.48, Y)); lab(net, (X + 30.48, Y))
    pw('GND', P(d, '1'), 'up'); pw('+3.3VA', P(d, '2'))

# ---------------------------------------------------------------- GATES
s.box('GATES: NPN inverters (threshold ~2.4 V), as CVSpeak / Palimpsest', g(144), g(60), g(200), g(124))
for k, (jr, jl, net) in enumerate((('J9', 'RESET', 'GATE_RESET'), ('J10', 'CLOCK', 'GATE_CLOCK'))):
    X, Y = g(180), g(72) + k * g(20)
    q = nx('Q')
    s.part(q, 'Transistor_BJT', 'MMBT3904', 'MMBT3904', X + 7.62, Y, 0, fp='Package_TO_SOT_SMD:SOT-23', lcsc='C20526', desc='gate inverter',
           text=((X + 12.7, Y - 1.27), (X + 12.7, Y + 1.27), 'left'))
    jack(jr, jl, X - 30.48, Y, mirror='x')
    rb = Rh('100k', X - 17.78, Y, 't', d='gate input')
    W(P(jr, 'T'), P(rb, '1')); W(P(rb, '2'), P(q, '1'))
    s.noconnect(P(jr, 'TN'))
    p = P(jr, 'S'); W(p, (p[0] + 2.54, p[1])); pw('GND', (p[0] + 2.54, p[1]))
    rp = Rv('33k', X - 10.16, Y + 6.35, 'l', d='gate divider: threshold ~2.4 V (2.4 V measured on Palimpsest)'); W((X - 10.16, Y), P(rp, '1')); pw('GND', P(rp, '2'))
    dd = nx('D')
    s.part(dd, 'Device', 'D', '1N4148W', X - 5.08, Y + 6.35, 270, fp='Diode_SMD:D_SOD-123', lcsc='C81598', desc='negative base clamp', text='r')
    W((X - 5.08, Y), P(dd, '1')); pw('GND', P(dd, '2'))
    pw('GND', P(q, '2'))
    cc = P(q, '3'); W(cc, (cc[0], cc[1] - 2.54))
    ru = Rv('10k', cc[0], cc[1] - 6.35, 'r', d='collector pull-up'); pw('+3V3', P(ru, '1'))
    W((cc[0], cc[1] - 2.54), (cc[0] + 7.62, cc[1] - 2.54)); lab(net, (cc[0] + 7.62, cc[1] - 2.54))
s.text('Gate high -> GPIO low (inverted in firmware).', g(146), g(118))

# ---------------------------------------------------------------- MUXES, POTS, BUTTONS
s.box('CONTROLS: 2 x 74HC4051 on 3V3A (shared selects), 8 pots; buttons on GPIO', g(204), g(60), g(326), g(124))
MUXES = (('U6', 'ADC_MUX_A', {'13': 'POT_ALGO', '14': 'POT_PITCH', '15': 'POT_SPREAD', '12': 'POT_A',
                              '1': 'POT_B', '5': 'POT_C', '2': 'POT_TIME', '4': 'POT_AMOUNT'}),
         ('U7', 'ADC_MUX_B', {'13': 'CV_ALGO', '14': 'CV_A', '15': 'CV_B', '12': 'CV_C',
                              '1': 'CV_SPREAD', '5': 'CV_TIME', '2': 'CV_AMOUNT', '4': 'MUX_B7'}))
for k, (u, com, ch) in enumerate(MUXES):
    UX, UY = g(220) + k * g(36), g(78)
    ic(u, '74xx', '74HC4051', '74HC4051', UX, UY, fp='Package_SO:SOIC-16_3.9x9.9mm_P1.27mm', lcsc='C132065',
       desc='8-ch analog mux', text=((UX + 5.08, UY + 20.32), (UX + 5.08, UY + 22.86), 'left'))
    term(u, '3', com)
    for n, net in (('11', 'MUX_S0'), ('10', 'MUX_S1'), ('9', 'MUX_S2')): term(u, n, net)
    term(u, '6', 'GND')
    p = P(u, '16'); W(p, (p[0], p[1] - 2.54)); pw('+3.3VA', (p[0], p[1] - 2.54))
    W((p[0], p[1] - 2.54), (p[0] + 7.62, p[1] - 2.54)); Cv('100n', p[0] + 7.62, p[1] - 6.35, 'r'); pw('GND', (p[0] + 7.62, p[1] - 10.16), 'up')
    pg, pv = P(u, '8'), P(u, '7')
    W(pg, (pg[0], pg[1] + 2.54)); W(pv, (pv[0], pv[1] + 2.54)); W((pg[0], pg[1] + 2.54), (pv[0], pv[1] + 2.54)); pw('GND', (pg[0], pg[1] + 2.54))
    for n, net in ch.items(): term(u, n, net)
s.text('Mux A: X0-X7 = ALGO PITCH SPREAD A B C TIME AMOUNT (pots).\n'
       'Mux B: X0-X6 = ALGO A B C SPREAD TIME AMOUNT (CVs), X7 spare.', g(208), g(94))
x = g(278)
lab('MUX_B7', (x, g(84)), 'r'); W((x, g(84)), (x, g(85.5)))
Rv('100k', x, g(85.5) + 3.81, 'r', d='spare mux input: defined at 0 V'); pw('GND', (x, g(85.5) + 7.62))
KN = ['ALGO', 'PITCH', 'SPREAD', 'A', 'B', 'C', 'TIME', 'AMOUNT']
for i, k in enumerate(KN):
    x, y = g(210) + i * g(12), g(108)
    rv = f'RV{i + 1}'
    s.part(rv, 'Device', 'R_Potentiometer', f'{k} B10K', x, y, 180, fp=FPOT,
           desc=f'Alpha RD901F 9 mm B10K, panel: {k}', text='r', extra={'Panel': k})
    pw('+3.3VA', P(rv, '3')); pw('GND', P(rv, '1'))
    stub(P(rv, '2'), f'POT_{k}', -2.54)
s.text('CW end = pin 3 = 3V3A: the reading rises clockwise.', g(208), g(115))
for i, (sw, b, net) in enumerate((('SW1', 'FX', 'BTN_FX'), ('SW2', 'LINK', 'BTN_LINK'), ('SW3', 'A/B', 'BTN_EDIT'))):
    x, y = g(298) + i * g(10), g(76)
    s.part(sw, 'Switch', 'SW_Push', b, x, y, 0, fp=FBTN, desc=f'12 mm round tact (DAIER TSL-A064), panel: {b}', text='t', extra={'Panel': b})
    p1 = P(sw, '1'); W(p1, (p1[0] - 2.54, p1[1]), (p1[0] - 2.54, p1[1] - 2.54))
    ru = Rv('10k', p1[0] - 2.54, p1[1] - 6.35, 'l', d='button pull-up'); pw('+3V3', P(ru, '1'))
    W((p1[0] - 2.54, p1[1]), (p1[0] - 2.54, p1[1] + 5.08)); lab(net, (p1[0] - 2.54, p1[1] + 5.08), 'l')
    gnd_right(P(sw, '2'))
s.text('Buttons: GPIO with 10k pull-up, press = 0 V.', g(290), g(90))

# ---------------------------------------------------------------- LEDS
s.box('LEDS: GPIO -> 1k -> 3 mm LED (about 1.3 mA); STATUS = red / green common cathode (green A, red B, both = linked)',
      g(4), g(128), g(140), g(156))
LEDS = [('LED_ALGO8', 'D_LED1', 'ALGO 8'), ('LED_ALGO4', 'D_LED2', 'ALGO 4'), ('LED_ALGO2', 'D_LED3', 'ALGO 2'),
        ('LED_ALGO1', 'D_LED4', 'ALGO 1'), ('LED_DLY', 'D_LED5', 'DLY'), ('LED_XOR', 'D_LED6', 'XOR'), ('LED_BIT', 'D_LED7', 'BIT')]
for i, (net, ref, pn) in enumerate(LEDS):
    LX, LY = g(12) + (i % 4) * g(30), g(136) + (i // 4) * g(8)
    lab(net, (LX - g(6), LY), 'l')
    rl = Rh('1k', LX - g(3), LY, 't', d='LED current ~1.3 mA')
    W((LX - g(6), LY), P(rl, '1'))
    s.part(ref, 'Device', 'LED', pn, LX + g(3), LY, 180, fp='LED_THT:LED_D3.0mm', desc=f'3 mm LED, panel: {pn}', text='t',
           extra={'Panel': pn})
    W(P(rl, '2'), P(ref, '2')); gnd_right(P(ref, '1'))
LX, LY = g(102), g(146)
s.part('D_LED8', 'Device', 'LED_Dual_AKA', 'STATUS G/R', LX, LY, 0, fp='LED_THT:LED_D3.0mm-3',
       desc='3 mm bi-colour LED, green / red, common cathode on the middle lead (pin 2), panel: STATUS', text='t',
       extra={'Panel': 'STATUS'})
for pin_, net in (('1', 'LED_GREEN'), ('3', 'LED_RED')):
    p = P('D_LED8', pin_)
    rl = Rh('1k', p[0] - g(4), p[1], 't', d='LED current ~1.3 mA')
    W(P(rl, '2'), p); W(P(rl, '1'), (P(rl, '1')[0] - 2.54, p[1])); lab(net, (P(rl, '1')[0] - 2.54, p[1]), 'l')
p = P('D_LED8', '2'); W(p, (p[0] + 5.08, p[1])); pw('GND', (p[0] + 5.08, p[1]))
s.text('D_LED8 pin 1 = green anode, 2 = common cathode, 3 = red anode: check the part (some swap the anodes;\n'
       'the firmware can swap the colours, but the cathode must be the middle lead).', g(70), g(153))

# ---------------------------------------------------------------- OP-AMP SUPPLIES
s.box('OP-AMP SUPPLIES (100n per pin, at the package); U5 units 3 / 4 unused', g(144), g(128), g(232), g(156))
for k, u in enumerate(('U3', 'U4', 'U5')):
    X, Y = g(156) + k * g(14), g(142)
    fp, d_, lc = OPS['TL074']
    s.part(u, 'Amplifier_Operational', 'TL074', 'TL074', X, Y, 0, unit=5, fp=fp, lcsc=lc, desc=d_, text=((X + 2.54, Y - 1.27), (X + 2.54, Y + 1.27), 'left'))
    a, b = P(u, '4'), P(u, '11')
    W(a, (a[0], a[1] - 5.08)); pw('+12V', (a[0], a[1] - 5.08))
    W(b, (b[0], b[1] + 5.08)); pw('-12V', (b[0], b[1] + 5.08), 'down')
    W((a[0], a[1] - 5.08), (a[0] - 5.08, a[1] - 5.08)); Cv('100n', a[0] - 5.08, a[1] - 1.27, 'l'); pw('GND', (a[0] - 5.08, a[1] + 2.54))
    W((b[0], b[1] + 5.08), (b[0] - 5.08, b[1] + 5.08)); Cv('100n', b[0] - 5.08, b[1] + 8.89, 'l'); pw('GND', (b[0] - 5.08, b[1] + 12.7))
for k, unit in enumerate((3, 4)):
    X, Y = g(204) + k * g(14), g(138)
    pl, mi, ou = OP('U5', 'TL074', unit, X, Y)
    W(pl, (pl[0] - 2.54, pl[1])); pw('GND', (pl[0] - 2.54, pl[1]), 'left')
    W(mi, (mi[0] - 2.54, mi[1]), (mi[0] - 2.54, Y + 5.08), (ou[0] + 2.54, Y + 5.08), (ou[0] + 2.54, Y), ou)
s.text('U5 units 3 / 4 unused: follower to ground.', g(198), g(150))

# ---------------------------------------------------------------- TEST POINTS
s.box('TEST POINTS (back of the board): rails, biases, ADC pins, DAC, gates, spares', g(236), g(128), g(326), g(156))
TPS = [['+12V', '-12V', '+5V', '+3V3', '+3.3VA', 'VSYS'],
       ['GND', 'GND', 'CV_BIAS', 'VOCT_BIAS', 'OUT_BIAS', 'ADC_PITCH'],
       ['ADC_MUX_A', 'ADC_MUX_B', 'DAC_A', 'DAC_B', 'GATE_RESET', 'GATE_CLOCK'],
       ['RUN', 'SPARE_21', 'SPARE_22', 'MUX_B7']]
for c, col in enumerate(TPS):
    for r, net in enumerate(col):
        x, y = g(244) + c * g(20), g(133) + r * g(3)
        tp = nx('TP')
        gnd = net == 'GND'
        s.part(tp, 'Connector', 'TestPoint', net, x, y, 270,
               fp='TestPoint:TestPoint_THTPad_D2.0mm_Drill1.0mm' if gnd else 'TestPoint:TestPoint_Pad_D1.5mm',
               desc=f'test point {net}', text=((x + 4.45, y - 1.27), (x + 4.45, y + 1.27), 'left'), bom=False)
        if net in POWER: pw(net, P(tp, '1'), 'left')
        else: stub(P(tp, '1'), net, -2.54)

s.write(OUT, TITLE)
print('wrote', OUT, len(s.syms), 'symbols')
