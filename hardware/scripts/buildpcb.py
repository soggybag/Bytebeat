"""Bytebeat: netlist the main board (2026-12-09, from CVSpeak). KiCad python, from the hardware folder:
   scripts/buildpcb.py
1. runs scripts/build_front.py (outline, panel parts, Pico 2, power header),
2. exports the schematic netlist and gives every pad its net, every footprint its symbol link (path) and value,
3. adds every part the placement study doesn't have (SMD, test points) on the BACK (JLC assembles that side), each
   one near the pads it connects to (ICs first, at fixed anchors; then by connectivity),
4. GND planes on In1.Cu / In2.Cu, design rules, Power netclass in Bytebeat.kicad_pro.
Overwrites Bytebeat.kicad_pcb: don't re-run after placing or routing by hand in KiCad."""
import subprocess, sys, os, json, math, atexit
import pcbnew
sys.path.insert(0, os.path.dirname(__file__))
from sx import parse, find, find1

PY = sys.executable
CLI = '/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli'
FPDIR = '/Applications/KiCad/KiCad.app/Contents/SharedSupport/footprints'
PRO = 'Bytebeat.kicad_pro'
PRO_SNAPSHOT = open(PRO).read()               # board.Save() rewrites the project file and drops the ERC / schematic settings
import tempfile
NETFILE = os.path.join(tempfile.gettempdir(), 'bytebeat_buildpcb.net')
ORIGIN = (100.0, 50.0)                       # panel (0, 0) on the KiCad page (as build_front.py)
BOARD = (1.4, 10.5, 59.2, 118.0)             # outline, panel coordinates (as panel_layout.py)
INSET = 0.8                                  # SMD courtyards stay this far inside the edge
mm, T = pcbnew.FromMM, pcbnew.ToMM
def V(x, y): return pcbnew.VECTOR2I(mm(ORIGIN[0] + x), mm(ORIGIN[1] + y))   # panel coords -> board


subprocess.run([PY, 'scripts/build_front.py'], check=True)
subprocess.run([CLI, 'sch', 'export', 'netlist', '-o', NETFILE, 'Bytebeat.kicad_sch'], check=True, capture_output=True)

# ---------------------------------------------------------------- netlist
t = parse(open(NETFILE).read())
comps = {}
for c in find(find1(t, 'components'), 'comp'):
    ref = find1(c, 'ref')[1]
    fields = {find1(f, 'name')[1]: (f[2] if len(f) > 2 and isinstance(f[2], str) else '') for f in find(find1(c, 'fields') or [], 'field')}
    comps[ref] = dict(value=find1(c, 'value')[1], fp=find1(c, 'footprint')[1], tstamp=find1(c, 'tstamps')[1], fields=fields)
nets = {}
for n in find(find1(t, 'nets'), 'net'):
    name = find1(n, 'name')[1]
    for nd in find(n, 'node'): nets[(find1(nd, 'ref')[1], find1(nd, 'pin')[1])] = name
POWER = {'GND', '+12V', '-12V', '+5V', '+3V3', '+3.3VA', '/VSYS'}
RAW = {nets[('J13', '1')], nets[('J13', '9')]}      # -12 / +12 before the protection diodes
nets_of = {}
for (r, p), n in nets.items(): nets_of.setdefault(r, set()).add(n)

# ---------------------------------------------------------------- board
b = pcbnew.LoadBoard('Bytebeat.kicad_pcb')
netinfo = {}
def net_of(name):
    if name not in netinfo:
        ni = pcbnew.NETINFO_ITEM(b, name); b.Add(ni); netinfo[name] = ni
    return netinfo[name]
HAND = ('J', 'RV', 'SW', 'DS', 'D_LED')        # panel parts, power header: hand-fitted -> no CPL line (JLC skips them)
NOBOM = {'U1'}                                  # the Pico is fitted by hand; test points too
def setup(fp, ref):
    c = comps[ref]
    fp.SetReference(ref); fp.SetValue(c['value'])
    fp.SetPath(pcbnew.KIID_PATH('/' + c['tstamp']))
    fp.SetExcludedFromPosFiles(ref.startswith(HAND) or ref == 'U1' or ref.startswith('TP'))
    fp.SetExcludedFromBOM(ref in NOBOM or ref.startswith('TP'))
    for k, v in c['fields'].items():
        if k not in ('Footprint', 'Reference', 'Value'):
            fp.SetField(k, v); fp.GetField(k).SetVisible(False)   # data only, no silk
    for pad in fp.Pads():
        n = nets.get((ref, pad.GetNumber()))
        pad.SetNet(net_of(n) if n else b.GetNetInfo().OrphanedItem())
    return fp
on_board = {fp.GetReference(): fp for fp in b.GetFootprints()}
for ref, fp in on_board.items():
    if ref not in comps: print('on the board but not in the schematic:', ref); continue
    want = comps[ref]['fp']
    have = f'{fp.GetFPID().GetLibNickname()}:{fp.GetFPID().GetLibItemName()}'
    if want != have: print(f'{ref}: footprint {have} on the board, {want} in the schematic')
    setup(fp, ref)

# ---------------------------------------------------------------- placement on the back
def load(libid):
    lib, name = libid.split(':')
    path = f'{lib}.pretty' if lib == 'Bytebeat' else f'{FPDIR}/{lib}.pretty'
    fp = pcbnew.FootprintLoad(path, name); fp.SetFPID(pcbnew.LIB_ID(lib, name)); return fp
def pp(ref, pin):                               # pad position, panel coords
    for p in on_board[ref].Pads():
        if p.GetNumber() == pin: return (T(p.GetPosition().x) - ORIGIN[0], T(p.GetPosition().y) - ORIGIN[1])
def bbox(fp, infl):
    cy = fp.GetCourtyard(pcbnew.B_CrtYd if fp.IsFlipped() else pcbnew.F_CrtYd)
    bb = cy.BBox() if cy.OutlineCount() else fp.GetBoundingBox(False)
    return (T(bb.GetLeft()) - ORIGIN[0] - infl, T(bb.GetTop()) - ORIGIN[1] - infl, T(bb.GetRight()) - ORIGIN[0] + infl, T(bb.GetBottom()) - ORIGIN[1] + infl)
CELL = 4.0
grid = {}
def add_obst(bx):
    for i in range(int(bx[0] // CELL), int(bx[2] // CELL) + 1):
        for j in range(int(bx[1] // CELL), int(bx[3] // CELL) + 1): grid.setdefault((i, j), []).append(bx)
def hit(a, c): return not (a[2] <= c[0] or c[2] <= a[0] or a[3] <= c[1] or c[3] <= a[1])
PICO_BOX = (4.8, 26.7, 56.2, 47.7)              # the Pico's body (raised, across the board): no test points under it
def free(bx, tht=False, tp=False):
    if tp and hit(bx, PICO_BOX): return False
    if tht:
        for i in range(int(bx[0] // CELL), int(bx[2] // CELL) + 1):
            for j in range(int(bx[1] // CELL), int(bx[3] // CELL) + 1):
                if any(hit(bx, o) for o in front.get((i, j), ())): return False
    if bx[0] < BOARD[0] + INSET or bx[1] < BOARD[1] + INSET or bx[2] > BOARD[2] - INSET or bx[3] > BOARD[3] - INSET: return False
    for i in range(int(bx[0] // CELL), int(bx[2] // CELL) + 1):
        for j in range(int(bx[1] // CELL), int(bx[3] // CELL) + 1):
            if any(hit(bx, o) for o in grid.get((i, j), ())): return False
    return True
front = {}                                      # front-side bodies: only through-hole parts placed from the back care
for fp in on_board.values():                    # through-hole pads block both sides; back-side bodies block the back
    for pad in fp.Pads():
        bb = pad.GetBoundingBox()
        add_obst((T(bb.GetLeft()) - ORIGIN[0] - 0.45, T(bb.GetTop()) - ORIGIN[1] - 0.45, T(bb.GetRight()) - ORIGIN[0] + 0.45, T(bb.GetBottom()) - ORIGIN[1] + 0.45))
    if fp.GetReference() == 'U1':               # Pico in 8.5 mm sockets: only the two socket strips block the back
        ys = sorted({T(p.GetPosition().y) - ORIGIN[1] for p in fp.Pads()}); xs = [T(p.GetPosition().x) - ORIGIN[0] for p in fp.Pads()]
        for y in ys: add_obst((min(xs) - 1.6, y - 1.6, max(xs) + 1.6, y + 1.6))      # across the board: horizontal rows
    elif fp.IsFlipped(): add_obst(bbox(fp, 0.3))
    else:
        bx = bbox(fp, 0.3)
        for i in range(int(bx[0] // CELL), int(bx[2] // CELL) + 1):
            for j in range(int(bx[1] // CELL), int(bx[3] // CELL) + 1): front.setdefault((i, j), []).append(bx)
add_obst((13.0, 10.6, 48.0, 16.2))             # top strip kept for the board ID silk (name, Super-Freq.com, version)

def put(ref, ax, ay, rots=(0, 90)):
    fp = load(comps[ref]['fp']); b.Add(fp); setup(fp, ref)
    fp.SetPosition(V(ax, ay)); fp.Flip(V(ax, ay), pcbnew.FLIP_DIRECTION_LEFT_RIGHT)
    tht = any(p.GetAttribute() == pcbnew.PAD_ATTRIB_PTH for p in fp.Pads())
    for r in range(0, 200):
        rad = r * 0.5; k_n = max(1, int(2 * math.pi * rad / 0.75))
        for k in range(k_n):
            ang = 2 * math.pi * k / k_n
            x, y = round((ax + rad * math.cos(ang)) * 4) / 4, round((ay + rad * math.sin(ang)) * 4) / 4
            for rot in rots:
                fp.SetOrientationDegrees(rot); fp.SetPosition(V(x, y))
                bx = bbox(fp, 0.1)
                if free(bx, tht, ref.startswith('TP')):
                    add_obst(bx); on_board[ref] = fp; return fp
    print('NO SPACE for', ref); on_board[ref] = fp; return fp

# ICs at anchors (panel coords, back side) near what they serve; put() spirals out from there
IC_AT = {'U6': (24.0, 37.0),   # 74HC4051: pots, under the Pico (between its socket strips), by the ADC pins 31-35
         'U7': (36.0, 37.0),   # 74HC4051: CV inputs, under the Pico
         'U9': (18.0, 52.0),   # LDO +3.3VA: by ADC_VREF (pin 35) and the muxes
         'U2': (47.0, 55.0),   # MCP4822: below the Pico's SPI pins (22-26), on its way to the outputs
         'U5': (47.0, 92.0),   # TL074: OUT A / OUT B (bottom right) and two spare units
         'U3': (14.0, 92.0),   # TL074: ALGO / A / B / C CV inputs (jack row 1)
         'U4': (40.0, 92.0),   # TL074: SPREAD / TIME / AMOUNT / PITCH inputs (jack row 2)
         'U8': (14.0, 104.0)}  # AP63205 buck, bottom left, away from the DAC and outputs
for ref, at in IC_AT.items(): put(ref, *at)
# power-only parts (decoupling, bulk): next to a supply pin on their rail, spread over the ICs on that rail
DECAP = sorted([r for r in comps if r[0] == 'C' and not (nets_of.get(r, set()) - POWER - RAW)],
               key=lambda r: (comps[r]['value'] != '100n', int(r[1:])))
SUPPLY_ICS = ('U2', 'U3', 'U4', 'U5', 'U6', 'U7', 'U8', 'U9', 'U1')
anchor, used = {}, {}
for cref in DECAP:
    ns = nets_of[cref] - {'GND'}
    if not ns: continue
    n = sorted(ns)[0]
    if n in RAW: anchor[cref] = pp('J13', '5'); continue
    pins = [(u, p) for (u, p), m in nets.items() if m == n and u in SUPPLY_ICS and u in on_board]
    if not pins: anchor[cref] = pp('J13', '5'); continue
    u, p = min(pins, key=lambda q: (used.get(q, 0), SUPPLY_ICS.index(q[0])))
    used[(u, p)] = used.get((u, p), 0) + 1; anchor[cref] = pp(u, p)
    print(f'  {cref} {comps[cref]["value"]:>5} {n:7s} -> {u}.{p}')
# everything else: next to the placed pads it shares a (non-power) net with, nearest-to-placed first
todo = [r for r in comps if r not in on_board and not r.startswith('TP')]
while todo:
    best = None
    for r in todo:
        if r in anchor: continue
        pts = [pp(r2, p2) for (r2, p2), n in nets.items() if n in (nets_of.get(r, set()) - POWER) and r2 in on_board and r2 != r]
        if pts and (best is None or len(pts) > best[1]): best = (r, len(pts), pts)
    if best is None:
        r = next((r for r in todo if r in anchor), todo[0]); at = anchor.get(r, (50, 60))
    else:
        r, _, pts = best; at = (sum(p[0] for p in pts) / len(pts), sum(p[1] for p in pts) / len(pts))
    put(r, *at); todo.remove(r)
# test points last, beside their net (rails at the header)
for r in sorted([r for r in comps if r.startswith('TP')], key=lambda r: int(r[2:])):
    n = nets[(r, '1')]
    if n in POWER: at = pp('J13', '5') if n in ('GND', '+12V', '-12V') else pp('U8', '1') if n == '+5V' else pp('U9', '5') if n == '+3.3VA' else pp('U1', '36' if n == '+3V3' else '39')
    else:
        pts = [pp(r2, p2) for (r2, p2), m in nets.items() if m == n and r2 in on_board and r2 != r]
        at = (sum(p[0] for p in pts) / len(pts), sum(p[1] for p in pts) / len(pts))
    put(r, *at, rots=(0,))
missing = set(comps) - {fp.GetReference() for fp in b.GetFootprints()}
print('footprints', len(b.GetFootprints()), 'missing', sorted(missing))

# ---------------------------------------------------------------- GND planes on the inner layers, design rules
for layer in (pcbnew.In1_Cu, pcbnew.In2_Cu):
    z = pcbnew.ZONE(b); z.SetLayer(layer); z.SetNet(net_of('GND'))
    ol = z.Outline(); ol.NewOutline()
    for x, y in ((BOARD[0], BOARD[1]), (BOARD[2], BOARD[1]), (BOARD[2], BOARD[3]), (BOARD[0], BOARD[3])): ol.Append(V(x, y))
    z.SetLocalClearance(mm(0.3)); z.SetMinThickness(mm(0.25)); z.SetThermalReliefGap(mm(0.3)); z.SetThermalReliefSpokeWidth(mm(0.4))
    z.SetZoneName('GND ' + b.GetLayerName(layer))
    if layer == pcbnew.In2_Cu: z.SetPadConnection(pcbnew.ZONE_CONNECTION_FULL)   # In2 also routes, so thermals there get starved
    b.Add(z)
ds = b.GetDesignSettings()
ds.m_TrackMinWidth = mm(0.15); ds.m_MinClearance = mm(0.15); ds.m_ViasMinSize = mm(0.5); ds.m_MinThroughDrill = mm(0.3)
ds.m_CopperEdgeClearance = mm(0.3); ds.m_HoleClearance = mm(0.25); ds.m_HoleToHoleMin = mm(0.2)
# board ID on the back silk (name, Super-Freq.com, version), in the reserved strip, between the button pad rows
VERSION = 'v0.1'
def board_id(b):
    for s, y, h in (('BYTEBEAT ' + VERSION, 12.4, 1.5), ('Super-Freq.com', 15.0, 1.0)):
        tx = pcbnew.PCB_TEXT(b); tx.SetText(s); tx.SetLayer(pcbnew.B_SilkS); tx.SetMirrored(True)
        tx.SetTextSize(pcbnew.VECTOR2I(mm(h), mm(h))); tx.SetTextThickness(mm(0.15 if h < 1.2 else 0.22))
        tx.SetPosition(V(30.5, y)); b.Add(tx)
board_id(b)
filler = pcbnew.ZONE_FILLER(b); filler.Fill(b.Zones())
b.Save('Bytebeat.kicad_pcb')
print('saved Bytebeat.kicad_pcb')

# ---------------------------------------------------------------- netclasses (after the save, which rewrites the project file)
def fix_pro():
    d = json.loads(PRO_SNAPSHOT)                 # merge onto the snapshot, not the rewritten file
    ns = d.setdefault('net_settings', {})
    classes = ns.get('classes') or []
    base = next((c for c in classes if c.get('name') == 'Default'), None) or {'name': 'Default'}
    base.update(track_width=0.25, clearance=0.2, via_diameter=0.6, via_drill=0.3)
    power = dict(base); power.update(name='Power', track_width=0.4, priority=0)
    base['priority'] = -1
    ns['classes'] = [base, power]
    heavy = sorted((POWER | RAW) - {'GND', '+3V3', '+3.3VA'})
    ns['netclass_patterns'] = [{'netclass': 'Power', 'pattern': p} for p in heavy]
    json.dump(d, open(PRO, 'w'), indent=2)
atexit.register(fix_pro)
