#!/Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/Current/bin/python3
"""Grid maze router for one connection Freerouting gives up on (2026-12-09: POT_C, RV6 -> U6).
   scripts/maze_route.py NET X1 Y1 X2 Y2   (KiCad mm; both ends must already be on copper of NET, e.g. vias)
Rasterises every copper item on F.Cu / In2.Cu / B.Cu (In1 is the GND plane) inflated by clearance + half width,
runs A* with a via cost, and writes locked tracks and vias. Run DRC afterwards."""
import sys, heapq, math
import pcbnew
NET, X1, Y1, X2, Y2 = sys.argv[1], *map(float, sys.argv[2:6])
mm, T = pcbnew.FromMM, pcbnew.ToMM
b = pcbnew.LoadBoard('Bytebeat.kicad_pcb')
G = 0.1; W = 0.25; CL = 0.2; VIA = 0.6
LAYERS = [pcbnew.F_Cu, pcbnew.In2_Cu, pcbnew.B_Cu]
x0, y0, x1, y1 = -1e9, -1e9, 1e9, 1e9   # whole board
bb = b.GetBoardEdgesBoundingBox()
x0, y0 = max(x0, T(bb.GetLeft()) + 0.5), max(y0, T(bb.GetTop()) + 0.5); x1, y1 = min(x1, T(bb.GetRight()) - 0.5), min(y1, T(bb.GetBottom()) - 0.5)
NX, NY = int((x1 - x0) / G) + 1, int((y1 - y0) / G) + 1
blk = [bytearray(NX * NY) for _ in LAYERS]
net = b.FindNet(NET).GetNetCode()
def mark(li, cx0, cy0, cx1, cy1, dist):   # dist(x, y) -> distance from the item edge; block if < keep
    for i in range(max(0, int((cx0 - x0) / G)), min(NX, int((cx1 - x0) / G) + 2)):
        for j in range(max(0, int((cy0 - y0) / G)), min(NY, int((cy1 - y0) / G) + 2)):
            if dist(x0 + i * G, y0 + j * G) < 0: blk[li][j * NX + i] = 1
def seg_d(px, py, ax, ay, bx, by):
    dx, dy = bx - ax, by - ay; L = dx * dx + dy * dy
    t = 0 if L == 0 else max(0, min(1, ((px - ax) * dx + (py - ay) * dy) / L))
    return math.hypot(px - (ax + t * dx), py - (ay + t * dy))
KEEP = CL + W / 2
for t in b.GetTracks():
    if t.GetNetCode() == net: continue
    if t.GetClass() == 'PCB_VIA':
        cx, cy, r = T(t.GetPosition().x), T(t.GetPosition().y), T(t.GetWidth(pcbnew.F_Cu)) / 2 + KEEP
        for li in range(3): mark(li, cx - r, cy - r, cx + r, cy + r, lambda x, y: math.hypot(x - cx, y - cy) - r)
        continue
    if t.GetLayer() not in LAYERS: continue
    li = LAYERS.index(t.GetLayer()); ax, ay, bx2, by2 = T(t.GetStart().x), T(t.GetStart().y), T(t.GetEnd().x), T(t.GetEnd().y)
    r = T(t.GetWidth()) / 2 + KEEP
    mark(li, min(ax, bx2) - r, min(ay, by2) - r, max(ax, bx2) + r, max(ay, by2) + r, lambda x, y: seg_d(x, y, ax, ay, bx2, by2) - r)
for f in b.GetFootprints():
    for p in f.Pads():
        if p.GetNetCode() == net: continue
        pb = p.GetBoundingBox(); px0, py0, px1, py1 = T(pb.GetLeft()) - KEEP, T(pb.GetTop()) - KEEP, T(pb.GetRight()) + KEEP, T(pb.GetBottom()) + KEEP
        for li, L in enumerate(LAYERS):
            if p.IsOnLayer(L) or p.GetAttribute() in (pcbnew.PAD_ATTRIB_PTH, pcbnew.PAD_ATTRIB_NPTH):
                mark(li, px0, py0, px1, py1, lambda x, y: -1)
VR = VIA / 2 + CL   # a via needs its own radius clear on all three layers
def via_ok(i, j):
    k = int(math.ceil((VR - W / 2 - CL + KEEP) / G))   # cells already inflated by KEEP; add the extra via radius
    extra = int(math.ceil((VIA / 2 - W / 2) / G))
    for li in range(3):
        for di in range(-extra, extra + 1):
            for dj in range(-extra, extra + 1):
                ii, jj = i + di, j + dj
                if not (0 <= ii < NX and 0 <= jj < NY) or blk[li][jj * NX + ii]: return False
    return True
def cell(x, y): return int(round((x - x0) / G)), int(round((y - y0) / G))
s, e = cell(X1, Y1), cell(X2, Y2)
for li in range(3):
    for (i, j) in (s, e):
        for di in range(-4, 5):
            for dj in range(-4, 5): blk[li][(j + dj) * NX + i + di] = 0   # the end vias are ours
start = [(0, (s[0], s[1], li)) for li in range(3)]
dist = {n: 0 for _, n in start}; prev = {}; pq = []
for _, n in start: heapq.heappush(pq, (math.hypot(e[0] - s[0], e[1] - s[1]), 0, n))
STEPS = [(1, 0, 1), (-1, 0, 1), (0, 1, 1), (0, -1, 1), (1, 1, 1.414), (1, -1, 1.414), (-1, 1, 1.414), (-1, -1, 1.414)]
VIACOST = 40; goal = None
while pq:
    f, d, n = heapq.heappop(pq)
    if d > dist.get(n, 1e18): continue
    i, j, li = n
    if (i, j) == e: goal = n; break
    nb = [((i + di, j + dj, li), c) for di, dj, c in STEPS]
    if via_ok(i, j): nb += [((i, j, l2), VIACOST) for l2 in range(3) if l2 != li]
    for (ii, jj, l2), c in nb:
        if not (0 <= ii < NX and 0 <= jj < NY) or blk[l2][jj * NX + ii]: continue
        if l2 == li and (ii, jj) != (i, j):
            pn = prev.get(n)
            if pn and pn[2] == li and (i - pn[0], j - pn[1]) != (ii - i, jj - j): c += 2   # bend cost
        nd = d + c
        if nd < dist.get((ii, jj, l2), 1e18):
            dist[(ii, jj, l2)] = nd; prev[(ii, jj, l2)] = n
            heapq.heappush(pq, (nd + math.hypot(e[0] - ii, e[1] - jj), nd, (ii, jj, l2)))
if not goal: sys.exit('no path')
path = [goal]
while path[-1] in prev: path.append(prev[path[-1]])
path.reverse()
P = lambda n: pcbnew.VECTOR2I(mm(x0 + n[0] * G), mm(y0 + n[1] * G))
nets = b.FindNet(NET); nseg = nvia = 0
k = 0
while k < len(path) - 1:
    a = path[k]; m = k + 1
    if path[m][2] != a[2]:
        v = pcbnew.PCB_VIA(b); v.SetPosition(P(a)); v.SetWidth(mm(VIA)); v.SetDrill(mm(0.3)); v.SetNet(nets); v.SetLocked(True); b.Add(v); nvia += 1
        k = m; continue
    d0 = (path[m][0] - a[0], path[m][1] - a[1])
    while m + 1 < len(path) and path[m + 1][2] == a[2] and (path[m + 1][0] - path[m][0], path[m + 1][1] - path[m][1]) == d0: m += 1
    t = pcbnew.PCB_TRACK(b); t.SetStart(P(a)); t.SetEnd(P(path[m])); t.SetWidth(mm(W)); t.SetLayer(LAYERS[a[2]]); t.SetNet(nets); t.SetLocked(True); b.Add(t); nseg += 1
    k = m
b.Save('Bytebeat.kicad_pcb')
print('routed %s: %d segments, %d vias, layers %s' % (NET, nseg, nvia, sorted({b.GetLayerName(LAYERS[n[2]]) for n in path})))
