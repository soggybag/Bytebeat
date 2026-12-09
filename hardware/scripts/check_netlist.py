"""Checks the exported netlist against the intended connections (catches wires that merge nets by accident).
   kicad-cli sch export netlist -o /tmp/bb.net Bytebeat.kicad_sch && python3 scripts/check_netlist.py /tmp/bb.net"""
import sys
sys.path.insert(0, 'scripts')
from sx import parse, find, find1
t = parse(open(sys.argv[1]).read())
net = {}; members = {}
for n in find(find1(t, 'nets'), 'net'):
    name = find1(n, 'name')[1].lstrip('/')
    for nd in find(n, 'node'):
        k = (find1(nd, 'ref')[1], find1(nd, 'pin')[1]); net[k] = name; members.setdefault(name, []).append(k)
vals = {find1(c, 'ref')[1]: find1(c, 'value')[1] for c in find(find1(t, 'components'), 'comp')}
bad = []
def want(ref, pin, name):
    got = net.get((ref, pin))
    if got != name: bad.append(f'{ref}.{pin}: {got} (want {name})')
def same(a, b, what):
    if net.get(a) != net.get(b) or net.get(a) is None: bad.append(f'{what}: {a}={net.get(a)} {b}={net.get(b)}')
# Pico
PICO = {1: 'LED_ALGO8', 2: 'LED_ALGO4', 4: 'LED_ALGO2', 5: 'LED_ALGO1', 6: 'LED_DLY', 7: 'LED_XOR', 9: 'LED_BIT',
        10: 'LED_GREEN', 11: 'LED_RED', 12: 'GATE_RESET', 14: 'GATE_CLOCK', 15: 'BTN_FX', 16: 'MUX_S0', 17: 'MUX_S1',
        19: 'MUX_S2', 20: 'BTN_LINK', 21: 'BTN_EDIT', 22: 'DAC_CS', 24: 'DAC_SCK', 25: 'DAC_SDI', 26: 'DAC_LDAC',
        31: 'ADC_PITCH', 32: 'ADC_MUX_A', 34: 'ADC_MUX_B', 35: '+3.3VA', 36: '+3V3', 39: 'VSYS'}
for p, n in PICO.items(): want('U1', str(p), n)
for p in (3, 8, 13, 18, 23, 28, 33, 38): want('U1', str(p), 'GND')
# DAC
for p, n in {'1': '+3.3VA', '2': 'DAC_CS', '3': 'DAC_SCK', '4': 'DAC_SDI', '5': 'DAC_LDAC', '6': 'DAC_B', '7': 'GND', '8': 'DAC_A'}.items(): want('U2', p, n)
# op-amp supplies
for u in ('U3', 'U4', 'U5'): want(u, '4', '+12V'); want(u, '11', '-12V')
# muxes
for u, com in (('U6', 'ADC_MUX_A'), ('U7', 'ADC_MUX_B')):
    want(u, '3', com); want(u, '11', 'MUX_S0'); want(u, '10', 'MUX_S1'); want(u, '9', 'MUX_S2')
    want(u, '6', 'GND'); want(u, '7', 'GND'); want(u, '8', 'GND'); want(u, '16', '+3.3VA')
for p, n in {'13': 'POT_ALGO', '14': 'POT_PITCH', '15': 'POT_SPREAD', '12': 'POT_A', '1': 'POT_B', '5': 'POT_C', '2': 'POT_TIME', '4': 'POT_AMOUNT'}.items(): want('U6', p, n)
for p, n in {'13': 'CV_ALGO', '14': 'CV_A', '15': 'CV_B', '12': 'CV_C', '1': 'CV_SPREAD', '5': 'CV_TIME', '2': 'CV_AMOUNT', '4': 'MUX_B7'}.items(): want('U7', p, n)
# pots: CW (pin 3) = 3V3A
for i, k in enumerate(['ALGO', 'PITCH', 'SPREAD', 'A', 'B', 'C', 'TIME', 'AMOUNT']):
    want(f'RV{i+1}', '3', '+3.3VA'); want(f'RV{i+1}', '1', 'GND'); want(f'RV{i+1}', '2', f'POT_{k}')
# buttons
for sw, n in (('SW1', 'BTN_FX'), ('SW2', 'BTN_LINK'), ('SW3', 'BTN_EDIT')): want(sw, '1', n); want(sw, '2', 'GND')
# LEDs (pin 2 = anode via 1k, pin 1 = cathode = GND); dual: 1 green, 2 K, 3 red
for k in range(1, 8): want(f'D_LED{k}', '1', 'GND')
want('D_LED8', '2', 'GND')
for ref, pin, gp in [(f'D_LED{k}', '2', n) for k, n in zip(range(1, 8), ['LED_ALGO8', 'LED_ALGO4', 'LED_ALGO2', 'LED_ALGO1', 'LED_DLY', 'LED_XOR', 'LED_BIT'])] + [('D_LED8', '1', 'LED_GREEN'), ('D_LED8', '3', 'LED_RED')]:
    n = net[(ref, pin)]; rs = [r for r, p in members[n] if r.startswith('R')]
    if len(members[n]) != 2 or len(rs) != 1 or vals[rs[0]] != '1k': bad.append(f'{ref}.{pin} not on one 1k: {members[n]}')
    else:
        other = [k for k in members[net[(rs[0], '1' if (rs[0], '2') in members[n] else '2')]]]
        if not any(k == ('U1', str([p for p, m in PICO.items() if m == gp][0])) for k in other): bad.append(f'{ref} 1k not to {gp}: {other}')
# jacks: CV inputs -> 100k -> op-amp inverting input of the right unit; outputs: 1k from U5 out
INV = {1: '2', 2: '6', 3: '9', 4: '13'}; OUTP = {1: '1', 2: '7', 3: '8', 4: '14'}; NON = {1: '3', 2: '5', 3: '10', 4: '12'}
CV = [('J1', 'CV_ALGO', 'U3', 1), ('J2', 'CV_A', 'U3', 2), ('J3', 'CV_B', 'U3', 3), ('J4', 'CV_C', 'U3', 4),
      ('J6', 'CV_SPREAD', 'U4', 1), ('J7', 'CV_TIME', 'U4', 2), ('J8', 'CV_AMOUNT', 'U4', 3), ('J5', 'ADC_PITCH', 'U4', 4)]
def via(a, val):   # the other end of the resistor of value val on node a
    for r, p in members[net[a]]:
        if r.startswith('R') and vals[r] == val: return (r, '2' if p == '1' else '1')
for j, out, u, unit in CV:
    want(j, 'S', 'GND')
    want(j, 'TN', 'GND')   # unpatched = 0 V (left open, the stage reads +1.5 V)
    r = via((j, 'T'), '100k')
    if not r or net[r] != net[(u, INV[unit])]: bad.append(f'{j} tip -> 100k -> {u} inv? {r}')
    want(u, NON[unit], 'VOCT_BIAS' if out == 'ADC_PITCH' else 'CV_BIAS')
    rf = via((u, INV[unit]), '33k' if out == 'ADC_PITCH' else '12k')
    if not rf or net[rf] != net[(u, OUTP[unit])]: bad.append(f'{u}{unit} feedback wrong {rf}')
    ro = via((u, OUTP[unit]), '1k')
    if not ro or net[ro] != out: bad.append(f'{u}{unit} out -> 1k -> {out}? {ro and net[ro]}')
    d = [r for r, p in members[out] if r.startswith('D') and p == '3']
    if len(d) != 1 or net[(d[0], '1')] != 'GND' or net[(d[0], '2')] != '+3.3VA': bad.append(f'{out} clamp {d}')
for j, dac, unit in (('J11', 'DAC_A', 1), ('J12', 'DAC_B', 2)):
    want(j, 'S', 'GND'); want('U5', NON[unit], 'OUT_BIAS')
    r = via(('U5', INV[unit]), '20k')
    if not r or net[r] != dac: bad.append(f'U5{unit} input not 20k from {dac}')
    rf = via(('U5', INV[unit]), '100k')
    if not rf or net[rf] != net[('U5', OUTP[unit])]: bad.append(f'U5{unit} feedback')
    ro = via(('U5', OUTP[unit]), '1k')
    if not ro or net[ro] != net[(j, 'T')]: bad.append(f'{j} not 1k from U5{unit}')
for unit in (3, 4): want('U5', NON[unit], 'GND'); same(('U5', INV[unit]), ('U5', OUTP[unit]), f'U5{unit} follower')
# gates: jack tip -> 100k -> base; collector = GATE net with 10k to 3V3
for j, q, n in (('J9', 'Q1', 'GATE_RESET'), ('J10', 'Q2', 'GATE_CLOCK')):
    r = via((j, 'T'), '100k')
    if not r or r != (via((q, '1'), '100k') and r) or net[r] != net[(q, '1')]: bad.append(f'{j} -> {q} base')
    want(q, '2', 'GND'); want(q, '3', n)
# bias dividers
def divider(n, top, bot):
    rs = [(r, p) for r, p in members[n] if r.startswith('R')]
    tops = [r for r, p in rs if vals[r] == top and net[(r, '2' if p == '1' else '1')] == '+3.3VA']
    bots = [r for r, p in rs if vals[r] == bot and net[(r, '2' if p == '1' else '1')] == 'GND']
    if len(tops) != 1 or len(bots) != 1: bad.append(f'{n} divider {rs}')
divider('CV_BIAS', '12k', '10k'); divider('VOCT_BIAS', '20k', '12k'); divider('OUT_BIAS', '33k', '12k')
# power
want('J13', '1', net[('J13', '2')]); want('U8', '1', '+5V'); want('U9', '5', '+3.3VA'); want('U9', '1', '+5V')
for p in ('3', '4', '5', '6', '7', '8'): want('J13', p, 'GND')
print('\n'.join(bad) if bad else 'netlist OK: %d nets, %d parts' % (len(members), len(vals)))
