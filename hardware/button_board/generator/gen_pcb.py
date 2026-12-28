"""Scoreboard button board: KiCad 7 PCB built with the pcbnew API.
Board frame: origin at board centre (case X = 0, case Y = 23 mm), +x = case +X (right),
+y = toward the FRONT of the case (case -Y). Top side (F.Cu) faces up, against the case top wall."""
import math, os, sys
import pcbnew
from pcbnew import FromMM as mm, VECTOR2I
import parts as P

PRJ = os.path.abspath(P.PROJECT)
PCB = f'{PRJ}/{P.PROJECT}.kicad_pcb'
OX, OY = 150.0, 100.0                       # sheet offset of the board centre
def V(x, y): return VECTOR2I(mm(OX + x), mm(OY + y))

# ---------------- geometry (shared with the case model) ----------------
BOARD_X = 121.5                             # half length
BOARD_Y = 6.8                               # half width  (13.6 mm)
THICK = 1.0
SW_X = {'SW1': -104.0, 'SW2': -40.0, 'SW3': 40.0, 'SW4': 104.0}
HOLES = [-116.0, -92.0, -56.0, 56.0, 92.0, 116.0]   # cap guide pins, d 6.0 NPTH
HOLE_D = 6.0

board = pcbnew.NewBoard(PCB)
ds = board.GetDesignSettings()
ds.SetBoardThickness(mm(THICK))
ds.m_MinClearance = mm(0.2)
ds.m_TrackMinWidth = mm(0.2)
ds.m_ViasMinSize = mm(0.5)
ds.m_MinThroughDrill = mm(0.3)
ds.m_CopperEdgeClearance = mm(0.3)
ds.m_HoleClearance = mm(0.25)
ds.m_HoleToHoleMin = mm(0.25)
nc = ds.m_NetSettings.m_DefaultNetClass
nc.SetClearance(mm(0.2)); nc.SetTrackWidth(mm(0.25)); nc.SetViaDiameter(mm(0.6)); nc.SetViaDrill(mm(0.3))

# ---------------- nets ----------------
NETNAMES = ['GND', '+3V3', '/SDA', '/SCL', '/IO0', '/IO1', '/IO2', '/IO3']
NET = {}
for n in NETNAMES:
    ni = pcbnew.NETINFO_ITEM(board, n); board.Add(ni); NET[n] = ni
def netof(name): return NET[name if name in ('GND', '+3V3') else '/' + name]

# ---------------- local footprints ----------------
LIBDIR = f'{PRJ}/scoreboard.pretty'
os.makedirs(LIBDIR, exist_ok=True)

def make_wirepads():
    fp = pcbnew.FOOTPRINT(board)
    fp.SetFPID(pcbnew.LIB_ID('scoreboard', 'WirePads_1x04_P2.54mm'))
    fp.SetAttributes(pcbnew.FP_SMD)
    for i in range(4):
        pad = pcbnew.PAD(fp)
        pad.SetNumber(str(i + 1)); pad.SetAttribute(pcbnew.PAD_ATTRIB_SMD)
        pad.SetShape(pcbnew.PAD_SHAPE_ROUNDRECT); pad.SetRoundRectRadiusRatio(0.2)
        pad.SetSize(VECTOR2I(mm(1.7), mm(2.6)))
        ls = pcbnew.LSET(); ls.AddLayer(pcbnew.F_Cu); ls.AddLayer(pcbnew.F_Mask)
        pad.SetLayerSet(ls)
        pad.SetPos0(VECTOR2I(mm(-3.81 + 2.54 * i), 0)); pad.SetPosition(VECTOR2I(mm(-3.81 + 2.54 * i), 0))
        fp.Add(pad)
    fp.Reference().SetText('J**'); fp.Value().SetText('WirePads_1x04_P2.54mm')
    return fp

def make_pinhole():
    fp = pcbnew.FOOTPRINT(board)
    fp.SetFPID(pcbnew.LIB_ID('scoreboard', 'PinHole_6.0mm_NPTH'))
    fp.SetAttributes(pcbnew.FP_BOARD_ONLY | pcbnew.FP_EXCLUDE_FROM_BOM | pcbnew.FP_EXCLUDE_FROM_POS_FILES)
    pad = pcbnew.PAD(fp)
    pad.SetNumber(''); pad.SetAttribute(pcbnew.PAD_ATTRIB_NPTH)
    pad.SetShape(pcbnew.PAD_SHAPE_CIRCLE)
    pad.SetSize(VECTOR2I(mm(HOLE_D), mm(HOLE_D))); pad.SetDrillSize(VECTOR2I(mm(HOLE_D), mm(HOLE_D)))
    ls = pcbnew.LSET.AllCuMask(); ls.AddLayer(pcbnew.F_Mask); ls.AddLayer(pcbnew.B_Mask); pad.SetLayerSet(ls)
    fp.Add(pad)
    fp.Reference().SetText('H**'); fp.Value().SetText('PinHole_6.0mm_NPTH')
    return fp

for maker in (make_wirepads, make_pinhole):
    f = maker()
    pcbnew.FootprintSave(LIBDIR, f)

def load(fpid):
    lib, name = fpid.split(':')
    path = LIBDIR if lib == 'scoreboard' else f'/usr/share/kicad/footprints/{lib}.pretty'
    fp = pcbnew.FootprintLoad(path, name)
    fp.SetFPID(pcbnew.LIB_ID(lib, name))
    return fp

FP = {}
def place(ref, x, y, rot=0.0, bottom=False):
    lib_id, value, fpid, extra = P.PARTS[ref]
    fp = load(fpid)
    fp.SetReference(ref); fp.SetValue(value)
    fp.SetPath(pcbnew.KIID_PATH(f'/{P.U("sym-" + ref)}'))
    board.Add(fp)
    fp.SetPosition(V(x, y)); fp.SetOrientationDegrees(rot)
    if bottom:
        fp.Flip(fp.GetPosition(), False)
    for pad in fp.Pads():
        n = P.NETS[ref].get(pad.GetNumber())
        if n: pad.SetNet(netof(n.lstrip('/')))
    FP[ref] = fp
    return fp

# switches: SW1-SW3 rotated 180 so pin 1 (signal) is the front row; SW4 keeps pin 1 at the back
for ref, cx in SW_X.items():
    if ref == 'SW4': place(ref, cx - 6.25, -2.5, 0)
    else:            place(ref, cx + 6.25, 2.5, 180)
place('U1', 68.0, 0.0, 0, bottom=True)
place('C1', 68.0, 4.6, 180, bottom=True)
place('J1', 80.0, 4.2, 0, bottom=True)
place('J2', 80.0, -3.725, 180)      # top side, cable entry faces the back edge, pin 1 on the right

for i, hx in enumerate(HOLES):
    fp = load('scoreboard:PinHole_6.0mm_NPTH')
    fp.SetReference(f'H{i + 1}'); fp.SetValue('Pin hole')
    board.Add(fp); fp.SetPosition(V(hx, 0))
    fp.Reference().SetVisible(False); fp.Value().SetVisible(False)

def padpos(ref, num, which=0):
    pads = [p for p in FP[ref].Pads() if p.GetNumber() == num]
    pads.sort(key=lambda p: p.GetPosition().x)
    p = pads[which].GetPosition()
    return (pcbnew.ToMM(p.x) - OX, pcbnew.ToMM(p.y) - OY)

U1p = {n: padpos('U1', n) for n in '12345678'}
print('U1 pads:', {k: (round(v[0], 3), round(v[1], 3)) for k, v in U1p.items()})
print('C1 pads:', padpos('C1', '1'), padpos('C1', '2'), ' J1:', [padpos('J1', str(i)) for i in range(1, 5)])

# ---------------- tracks ----------------
def track(pts, net, w=0.25, layer=pcbnew.B_Cu):
    for (x0, y0), (x1, y1) in zip(pts[:-1], pts[1:]):
        t = pcbnew.PCB_TRACK(board)
        t.SetStart(V(x0, y0)); t.SetEnd(V(x1, y1)); t.SetWidth(mm(w))
        t.SetLayer(layer); t.SetNet(NET[net]); board.Add(t)

def via(x, y, net):
    v = pcbnew.PCB_VIA(board)
    v.SetPosition(V(x, y)); v.SetDrill(mm(0.3)); v.SetWidth(mm(0.6)); v.SetNet(NET[net])
    board.Add(v)

p = U1p
sw1 = padpos('SW1', '1', 1)    # right-hand pin-1 pad of each switch
sw2 = padpos('SW2', '1', 1)
sw3 = padpos('SW3', '1', 1)
sw4 = padpos('SW4', '1', 0)    # left-hand pin-1 pad (back row)
print('switch signal pads:', sw1, sw2, sw3, sw4)
track([p['1'], (64.0, p['1'][1]), (64.0 - (5.8 - p['1'][1]), 5.8), (sw1[0], 5.8), sw1], '/IO0')
track([p['2'], (64.3, p['2'][1]), (64.3 - (5.05 - p['2'][1]), 5.05), (sw2[0], 5.05), sw2], '/IO1')
track([p['3'], (64.6, p['3'][1]), (64.6 - (4.3 - p['3'][1]), 4.3), (sw3[0], 4.3), sw3], '/IO2')
track([p['5'], (72.3, p['5'][1]), (72.3 + (p['5'][1] + 5.0), -5.0), (sw4[0], -5.0), sw4], '/IO3')
j = {i: padpos('J1', str(i)) for i in range(1, 5)}
track([p['6'], (j[4][0], p['6'][1]), j[4]], '/SCL')
track([p['7'], (j[3][0], p['7'][1]), j[3]], '/SDA')
track([p['8'], (j[2][0], p['8'][1]), j[2]], '+3V3', w=0.4)
c1v = padpos('C1', '1'); c1g = padpos('C1', '2')
track([(70.0, p['8'][1]), (70.0, c1v[1]), c1v], '+3V3', w=0.4)
track([p['4'], (62.8, p['4'][1])], 'GND', w=0.4)
via(62.8, p['4'][1], 'GND')
track([c1g, (66.0, c1g[1])], 'GND', w=0.4)
via(65.6, c1g[1] + 0.9, 'GND'); track([(66.0, c1g[1]), (65.6, c1g[1] + 0.9)], 'GND', w=0.4)

# J2 (JST-SH on the top side) joins the bus: F.Cu up from its pads, vias onto the B.Cu traces
j2 = {n: padpos('J2', n) for n in '1234'}
print('J2 pads:', j2)
track([j2['2'], (j2['2'][0], -0.635)], '/SCL', layer=pcbnew.F_Cu); via(j2['2'][0], -0.635, '/SCL')
track([j2['3'], (j2['3'][0], 2.4)], '+3V3', w=0.4, layer=pcbnew.F_Cu); via(j2['3'][0], 2.4, '+3V3')
track([(j2['3'][0], 2.4), (j[2][0], 2.4)], '+3V3', w=0.4)
track([j2['1'], (j2['1'][0], 2.0)], '/SDA', layer=pcbnew.F_Cu); via(j2['1'][0], 2.0, '/SDA')
track([(j2['1'][0], 2.0), (j[3][0], 2.0)], '/SDA')

# KiCad 7 treats duplicated pad numbers as separate pads: join each switch's two signal pads
for ref, net in (('SW1', '/IO0'), ('SW2', '/IO1'), ('SW3', '/IO2'), ('SW4', '/IO3')):
    a, b = padpos(ref, '1', 0), padpos(ref, '1', 1)
    track([a, b], net, layer=pcbnew.F_Cu)

# ---------------- GND stitching vias (kept clear of holes, pads and tracks) ----------------
def seg_dist(px, py, a, b):
    (x0, y0), (x1, y1) = a, b
    dx, dy = x1 - x0, y1 - y0
    L = dx * dx + dy * dy
    t = 0 if L == 0 else max(0, min(1, ((px - x0) * dx + (py - y0) * dy) / L))
    return math.hypot(px - (x0 + t * dx), py - (y0 + t * dy))

def clear_for_via(x, y):
    if abs(x) > BOARD_X - 1.2 or abs(y) > BOARD_Y - 1.0: return False
    if any(math.hypot(x - h, y) < HOLE_D / 2 + 0.9 for h in HOLES): return False
    for fp in board.GetFootprints():
        for pad in fp.Pads():
            if pad.GetAttribute() == pcbnew.PAD_ATTRIB_NPTH: continue
            q = pad.GetPosition(); s = pad.GetSize()
            r = max(pcbnew.ToMM(s.x), pcbnew.ToMM(s.y)) / 2
            if math.hypot(x - (pcbnew.ToMM(q.x) - OX), y - (pcbnew.ToMM(q.y) - OY)) < r + 0.9: return False
    for t in board.GetTracks():
        if t.GetNetname() == 'GND': continue
        a = (pcbnew.ToMM(t.GetStart().x) - OX, pcbnew.ToMM(t.GetStart().y) - OY)
        b = (pcbnew.ToMM(t.GetEnd().x) - OX, pcbnew.ToMM(t.GetEnd().y) - OY)
        if seg_dist(x, y, a, b) < pcbnew.ToMM(t.GetWidth()) / 2 + 0.3 + 0.35: return False
    return True

n_st = 0
for y in (0.0, -5.2, 5.4):
    x = -118.0
    while x <= 118.0:
        if clear_for_via(x, y):
            via(x, y, 'GND'); n_st += 1; x += 9.0
        else:
            x += 1.0
print('stitching vias:', n_st)

# ---------------- outline ----------------
def edge_line(a, b):
    s = pcbnew.PCB_SHAPE(board); s.SetShape(pcbnew.SHAPE_T_SEGMENT)
    s.SetStart(V(*a)); s.SetEnd(V(*b)); s.SetLayer(pcbnew.Edge_Cuts); s.SetWidth(mm(0.1)); board.Add(s)
def edge_arc(c, r, a0):
    s = pcbnew.PCB_SHAPE(board); s.SetShape(pcbnew.SHAPE_T_ARC)
    pts = [(c[0] + r * math.cos(math.radians(a)), c[1] + r * math.sin(math.radians(a))) for a in (a0, a0 + 45, a0 + 90)]
    s.SetArcGeometry(V(*pts[0]), V(*pts[1]), V(*pts[2]))
    s.SetLayer(pcbnew.Edge_Cuts); s.SetWidth(mm(0.1)); board.Add(s)
R = 1.0; X, Y = BOARD_X, BOARD_Y
edge_line((-X + R, -Y), (X - R, -Y)); edge_line((X, -Y + R), (X, Y - R))
edge_line((X - R, Y), (-X + R, Y)); edge_line((-X, Y - R), (-X, -Y + R))
edge_arc((X - R, -Y + R), R, 270); edge_arc((X - R, Y - R), R, 0)
edge_arc((-X + R, Y - R), R, 90); edge_arc((-X + R, -Y + R), R, 180)

# ---------------- GND pours, both layers ----------------
for layer in (pcbnew.F_Cu, pcbnew.B_Cu):
    z = pcbnew.ZONE(board)
    z.SetLayer(layer); z.SetNet(NET['GND'])
    o = z.Outline(); o.NewOutline()
    for (x, y) in ((-X, -Y), (X, -Y), (X, Y), (-X, Y)):
        o.Append(mm(OX + x), mm(OY + y))
    z.SetLocalClearance(mm(0.3)); z.SetMinThickness(mm(0.25))
    z.SetPadConnection(pcbnew.ZONE_CONNECTION_THERMAL)
    z.SetThermalReliefGap(mm(0.4)); z.SetThermalReliefSpokeWidth(mm(0.45))
    z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS)
    board.Add(z)

# ---------------- silkscreen ----------------
def txt(s, x, y, layer, size=1.0, rot=0, th=0.15):
    t = pcbnew.PCB_TEXT(board); t.SetText(s); t.SetPosition(V(x, y)); t.SetLayer(layer)
    t.SetTextSize(VECTOR2I(mm(size), mm(size))); t.SetTextThickness(mm(th)); t.SetTextAngleDegrees(rot)
    if layer in (pcbnew.B_SilkS, pcbnew.B_Fab): t.SetMirrored(True)
    board.Add(t)
txt('L', -120.2, -4.9, pcbnew.F_SilkS, 1.0); txt('R', 120.2, -4.9, pcbnew.F_SilkS, 1.0)
txt('L', -120.2, -4.9, pcbnew.B_SilkS, 1.0); txt('R', 120.2, -4.9, pcbnew.B_SilkS, 1.0)
txt('TOP: switches this side', 0, 0, pcbnew.F_SilkS, 1.0)
for i, name in enumerate(('GND', '3V3', 'SDA', 'SCL')):
    txt(name, j[i + 1][0], 6.15, pcbnew.B_SilkS, 0.8, th=0.12)
txt('SDA=IO45 SCL=IO46', 82.5, -4.6, pcbnew.B_SilkS, 0.8, th=0.12)
txt('PCA9536 0x41', 66.0, -4.6, pcbnew.B_SilkS, 0.8, th=0.12)
txt('SCOREBOARD BUTTONS v2', 0, -4.6, pcbnew.B_SilkS, 1.0)
txt('J2 on top: SH1.0 cable to driver GPIO', 26.0, -4.6, pcbnew.B_SilkS, 0.8, th=0.12)
txt('GPIO', 86.6, -4.4, pcbnew.F_SilkS, 0.8, th=0.12)
for ref, fp in FP.items():
    fp.Reference().SetTextSize(VECTOR2I(mm(0.8), mm(0.8))); fp.Reference().SetTextThickness(mm(0.12))
    fp.Value().SetVisible(False)
for ref in SW_X:
    FP[ref].Reference().SetPosition(V(SW_X[ref], -1.0 if ref != 'SW4' else 1.0))
FP['U1'].Reference().SetPosition(V(68.0, -3.3)); FP['C1'].Reference().SetPosition(V(64.6, 4.6))
FP['J1'].Reference().SetPosition(V(86.2, 4.2))
FP['J2'].Reference().SetPosition(V(73.6, -4.4))

filler = pcbnew.ZONE_FILLER(board)
filler.Fill(board.Zones())
pcbnew.SaveBoard(PCB, board)
print('saved', PCB)
