"""Bytebeat main board: mechanical placement (2026-12-09, from CVSpeak). KiCad python, from the hardware folder:
   scripts/build_front.py
Writes Bytebeat.kicad_pcb from scratch: 4 layers, outline, the 12 HP panel outline, rail zones and mounting holes on
User.1 / User.2, every panel part from tools/make_panel.py (through scripts/panel_layout.py), the Pico 2 and the
Eurorack power header on the back. No nets: scripts/buildpcb.py runs this first, then adds the nets and the SMD."""
import os, sys
import pcbnew
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from panel_layout import *

mm, T = pcbnew.FromMM, pcbnew.ToMM
def V(x, y): return pcbnew.VECTOR2I(mm(ORIGIN[0] + x), mm(ORIGIN[1] + y))
def load(lib, name, nick):
    fp = pcbnew.FootprintLoad(lib, name); fp.SetFPID(pcbnew.LIB_ID(nick, name)); return fp
fps = {}
for ref, kind, label, x, y in PARTS:
    lib, name, rot, anchor = FOOT[kind]
    fps[ref] = (load(lib, name, LIBNAME[kind]), rot, anchor, x, y, label)
pico = load(FPLIB + 'Module.pretty', 'RaspberryPi_Pico_Common_THT', 'Module')
pwr = load(FPLIB + 'Connector_IDC.pretty', 'IDC-Header_2x05_P2.54mm_Vertical', 'Connector_IDC')

b = pcbnew.BOARD()
b.SetCopperLayerCount(4)
def rect(x0, y0, x1, y1, layer, w=0.1):
    s = pcbnew.PCB_SHAPE(b); s.SetShape(pcbnew.SHAPE_T_RECT); s.SetStart(V(x0, y0)); s.SetEnd(V(x1, y1)); s.SetLayer(layer); s.SetWidth(mm(w)); b.Add(s)
def circle(x, y, r, layer, w=0.1):
    s = pcbnew.PCB_SHAPE(b); s.SetShape(pcbnew.SHAPE_T_CIRCLE); s.SetCenter(V(x, y)); s.SetEnd(V(x + r, y)); s.SetLayer(layer); s.SetWidth(mm(w)); b.Add(s)
def text(t, x, y, layer, size=1.0):
    s = pcbnew.PCB_TEXT(b); s.SetText(t); s.SetPosition(V(x, y)); s.SetLayer(layer); s.SetTextSize(pcbnew.VECTOR2I(mm(size), mm(size))); s.SetTextThickness(mm(size * 0.15)); b.Add(s)
rect(*BOARD, pcbnew.Edge_Cuts)
rect(0, 0, PANEL_W, PANEL_H, pcbnew.User_1, 0.15)
rect(0, 0, PANEL_W, RAIL, pcbnew.User_2); rect(0, PANEL_H - RAIL, PANEL_W, PANEL_H, pcbnew.User_2)
for hx in HOLES_X:
    for hy in HOLES_Y: circle(hx, hy, 1.6, pcbnew.User_1)
text('12 HP panel (User.1), rails (User.2)', PANEL_W / 2, 6.0, pcbnew.User_1)

for ref, (fp, rot, anchor, x, y, label) in fps.items():
    b.Add(fp); fp.SetReference(ref); fp.SetValue(label); fp.SetOrientationDegrees(rot); fp.SetPosition(pcbnew.VECTOR2I(0, 0))
    probe = pcbnew.PCB_SHAPE(fp); probe.SetShape(pcbnew.SHAPE_T_CIRCLE); probe.SetCenter(pcbnew.VECTOR2I(mm(anchor[0]), mm(anchor[1])))
    probe.Rotate(pcbnew.VECTOR2I(0, 0), pcbnew.EDA_ANGLE(rot, pcbnew.DEGREES_T))
    fp.SetPosition(V(x, y) - probe.GetCenter())
    fp.SetField('Panel', label)
    text(label, x, y + (-8.0 if ref.startswith('RV') else 7.4), pcbnew.User_1, 0.9)

# Pico 2 on the back, in 8.5 mm female sockets (pins soldered on the front; the Pico sits 8.5 mm off the board, so the
# SMD under it are clear, and it can be swapped). It lies ACROSS the board: its pin rows run horizontally at y 28.28 and
# 46.06, in the gaps between the pot rows (pot courtyards end at 26.7 / start at 30.36, end at 44.2 / start at 48.36),
# so no front body sits on a socket pin. Pin 1 and the USB at the left edge (reach it with the module out of the rack).
PICO_PIN1 = (6.35, 28.28)            # pins 1-20 run right along y 28.28, 40-21 along y 46.06
b.Add(pico); pico.SetReference('U1'); pico.SetValue('Pico 2')
pico.Flip(pico.GetPosition(), pcbnew.FLIP_DIRECTION_LEFT_RIGHT)
pico.SetOrientationDegrees(-90)
p1 = next(p for p in pico.Pads() if p.GetNumber() == '1').GetPosition()
pico.SetPosition(pico.GetPosition() + V(*PICO_PIN1) - p1)
# the footprint's keepout (for a Pico soldered flat on its pads) doesn't apply to a socketed one: turn its rules off
for z in pico.Zones():
    if z.GetIsRuleArea() and z.GetDoNotAllowTracks():
        z.SetDoNotAllowTracks(False); z.SetDoNotAllowVias(False); z.SetDoNotAllowPads(False); z.SetDoNotAllowZoneFills(False)
# the SMD go under the raised Pico, so its courtyard is just the two socket strips (8.5 mm female, 2.54 wide)
for g in list(pico.GraphicalItems()):
    if g.GetLayer() == pcbnew.B_CrtYd: g.SetLayer(pcbnew.B_Fab)      # keep the outline as fab, not courtyard
ys = sorted({p.GetPosition().y for p in pico.Pads()}); xs = [p.GetPosition().x for p in pico.Pads()]
for y in ys:                                  # the Pico lies across the board: one strip per (horizontal) pin row
    s = pcbnew.PCB_SHAPE(pico); s.SetShape(pcbnew.SHAPE_T_RECT); s.SetLayer(pcbnew.B_CrtYd); s.SetWidth(mm(0.05))
    s.SetStart(pcbnew.VECTOR2I(min(xs) - mm(1.52), y - mm(1.52))); s.SetEnd(pcbnew.VECTOR2I(max(xs) + mm(1.52), y + mm(1.52))); pico.Add(s)
assert len(ys) == 2, ys

# power header on the back, vertical, its pins in the gap between the jack columns at x 23.2 and 37.8 (jack courtyards
# end at 28.24 and start at 32.76; the pins sit at 29.23 / 31.77). Pin 1 (-12 V, red stripe) at the top.
PWR_PIN1 = (31.77, 86.0)               # flipped: the second column lands 2.54 to the left (29.23)
b.Add(pwr); pwr.SetReference('J13'); pwr.SetValue('EURO_PWR_2x5')
pwr.Flip(pwr.GetPosition(), pcbnew.FLIP_DIRECTION_LEFT_RIGHT)
q1 = next(p for p in pwr.Pads() if p.GetNumber() == '1').GetPosition()
pwr.SetPosition(pwr.GetPosition() + V(*PWR_PIN1) - q1)
b.Save('Bytebeat.kicad_pcb')
print('saved', len(fps) + 2, 'footprints')
