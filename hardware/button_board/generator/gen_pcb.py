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
# the tab at the back that carries the two 4-pin headers. Their pins end in the pocket that the case has
# in its top wall there (case X 74.5 to 85.5, Y 24.4 to 37), and their plugs lie along the board
TAB_X0, TAB_X1, TAB_Y = 73.2, 86.8, -14.4
HDR_X = {'J1': 77.5, 'J2': 82.5}            # J1 opens to the left, J2 to the right
HDR_Y = -5.38                               # the GND row; 3V3, SDA and SCL follow every 2.54 mm to the back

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

def write_header():
    """KiCad's right-angle 1x04 header, without the silkscreen of the pins: they reach over the board's edge."""
    src = '/usr/share/kicad/footprints/Connector_PinHeader_2.54mm.pretty/PinHeader_1x04_P2.54mm_Horizontal.kicad_mod'
    keep = [l for l in open(src) if not (l.lstrip().startswith('(fp_line') and '"F.SilkS"' in l)]
    name = 'PinHeader_1x04_P2.54mm_Side'
    open(f'{LIBDIR}/{name}.kicad_mod', 'w').write(''.join(keep).replace('PinHeader_1x04_P2.54mm_Horizontal"', name + '"', 1))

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

write_header()
pcbnew.FootprintSave(LIBDIR, make_pinhole())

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
place('R1', 73.6, 4.5, 180, bottom=True)     # pad 1, 3V3, towards each other
place('R2', 78.0, 4.5, 0, bottom=True)
# headers on the underside, bodies outwards. Seen from below they are the same part turned half a turn,
# so pin 1 is at the back on J1 and at the front on J2: the rows line up by net, not by number
place('J1', HDR_X['J1'], HDR_Y - 3 * 2.54, 180, bottom=True)
place('J2', HDR_X['J2'], HDR_Y, 0, bottom=True)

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
print('C1 pads:', padpos('C1', '1'), padpos('C1', '2'), ' J1:', [padpos('J1', str(i)) for i in range(1, 5)], ' J2:', [padpos('J2', str(i)) for i in range(1, 5)])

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
# IO3 crosses over the bus on the top side, between the headers and the guide pin hole
via(72.2, p['5'][1], '/IO3'); track([p['5'], (72.2, p['5'][1])], '/IO3')
track([(72.2, p['5'][1]), (72.2 + (p['5'][1] + 3.65), -3.65), (96.6, -3.65), sw4], '/IO3', layer=pcbnew.F_Cu)
# the bus: from the expander past J1's outer side to its pins, then straight across to J2
j1 = {P.NETS['J1'][str(i)]: padpos('J1', str(i)) for i in range(1, 5)}
j2 = {P.NETS['J2'][str(i)]: padpos('J2', str(i)) for i in range(1, 5)}
for n in j1: assert abs(j1[n][1] - j2[n][1]) < 1e-6, n
track([p['6'], (74.5, p['6'][1]), (74.5, j1['SCL'][1]), j1['SCL'], j2['SCL']], '/SCL')
track([p['7'], (75.1, p['7'][1]), (75.1, j1['SDA'][1]), j1['SDA'], j2['SDA']], '/SDA')
track([p['8'], (75.8, p['8'][1]), (75.8, j1['+3V3'][1]), j1['+3V3']], '+3V3', w=0.4)
track([j1['+3V3'], j2['+3V3']], '+3V3', w=0.8)        # the ESP32-C6 draws its current through here
track([j1['GND'], j2['GND']], 'GND', w=0.8)
c1v = padpos('C1', '1'); c1g = padpos('C1', '2')
track([(70.0, p['8'][1]), (70.0, c1v[1]), c1v], '+3V3', w=0.4)
track([p['4'], (62.8, p['4'][1])], 'GND', w=0.4)
via(62.8, p['4'][1], 'GND')
track([c1g, (66.0, c1g[1])], 'GND', w=0.4)
via(65.6, c1g[1] + 0.9, 'GND'); track([(66.0, c1g[1]), (65.6, c1g[1] + 0.9)], 'GND', w=0.4)

# the pull-ups: 3V3 between them, the two signals cross it on the top side
r = {(a, b): padpos(a, b) for a in ('R1', 'R2') for b in '12'}
track([(75.8, p['8'][1]), (75.8, r['R1', '1'][1])], '+3V3', w=0.4)
track([r['R1', '1'], r['R2', '1']], '+3V3', w=0.4)
for ref, net, x0, pin in (('R1', '/SCL', 73.4, '6'), ('R2', '/SDA', 74.2, '7')):
    x1, y1 = r[ref, '2']
    via(x0, p[pin][1], net); via(x1, 2.85, net)
    track([(x0, p[pin][1]), (x1, 2.85)], net, layer=pcbnew.F_Cu)
    track([(x1, 2.85), (x1, y1)], net)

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
R = 1.0; X, Y = BOARD_X, BOARD_Y; A0, A1, AY = TAB_X0, TAB_X1, TAB_Y
edge_line((-X + R, -Y), (A0 - R, -Y)); edge_arc((A0 - R, -Y - R), R, 0)                  # back edge up to the tab
edge_line((A0, -Y - R), (A0, AY + R)); edge_arc((A0 + R, AY + R), R, 180)
edge_line((A0 + R, AY), (A1 - R, AY)); edge_arc((A1 - R, AY + R), R, 270)
edge_line((A1, AY + R), (A1, -Y - R)); edge_arc((A1 + R, -Y - R), R, 90)
edge_line((A1 + R, -Y), (X - R, -Y)); edge_line((X, -Y + R), (X, Y - R))
edge_line((X - R, Y), (-X + R, Y)); edge_line((-X, Y - R), (-X, -Y + R))
edge_arc((X - R, -Y + R), R, 270); edge_arc((X - R, Y - R), R, 0)
edge_arc((-X + R, Y - R), R, 90); edge_arc((-X + R, -Y + R), R, 180)

# ---------------- GND pours, both layers ----------------
for layer in (pcbnew.F_Cu, pcbnew.B_Cu):
    z = pcbnew.ZONE(board)
    z.SetLayer(layer); z.SetNet(NET['GND'])
    o = z.Outline(); o.NewOutline()
    for (x, y) in ((-X, -Y), (A0, -Y), (A0, AY), (A1, AY), (A1, -Y), (X, -Y), (X, Y), (-X, Y)):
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
for name in ('GND', '3V3', 'SDA', 'SCL'):       # between the headers, for both of them
    for layer in (pcbnew.F_SilkS, pcbnew.B_SilkS):
        txt(name, sum(HDR_X.values()) / 2, j1['+3V3' if name == '3V3' else name][1], layer, 0.8, th=0.12)
txt('J1 DRIVER', 76.6, -2.7, pcbnew.B_SilkS, 0.8, th=0.12)
txt('J2 ESP32-C6', 85.7, -2.7, pcbnew.B_SilkS, 0.8, th=0.12)
txt('SCL: IO45, C6 19', 87.4, 3.9, pcbnew.B_SilkS, 0.8, th=0.12)
txt('SDA: IO46, C6 20', 87.4, 5.3, pcbnew.B_SilkS, 0.8, th=0.12)
txt('PCA9536 0x41', 62.4, -5.2, pcbnew.B_SilkS, 0.8, th=0.12)
txt('R1 2.2k', 73.2, 6.0, pcbnew.B_SilkS, 0.8, th=0.12); txt('R2 2.2k', 78.7, 6.0, pcbnew.B_SilkS, 0.8, th=0.12)
txt('SCOREBOARD BUTTONS v4', 0, -4.6, pcbnew.B_SilkS, 1.0)
txt('J1 AND J2 ARE THE SAME BUS', 22.0, -4.6, pcbnew.B_SilkS, 0.8, th=0.12)
for ref, fp in FP.items():
    fp.Reference().SetTextSize(VECTOR2I(mm(0.8), mm(0.8))); fp.Reference().SetTextThickness(mm(0.12))
    fp.Value().SetVisible(False)
for ref in SW_X:
    FP[ref].Reference().SetPosition(V(SW_X[ref], -1.0 if ref != 'SW4' else 1.0))
FP['U1'].Reference().SetPosition(V(68.0, -3.3)); FP['C1'].Reference().SetPosition(V(64.6, 4.6))
for ref in (*HDR_X, 'R1', 'R2'): FP[ref].Reference().SetVisible(False)      # the text next to them says more

filler = pcbnew.ZONE_FILLER(board)
filler.Fill(board.Zones())
pcbnew.SaveBoard(PCB, board)
# fill once more from the saved file: the holes without copper are only cut out of the pours after a reload
board = pcbnew.LoadBoard(PCB)
pcbnew.ZONE_FILLER(board).Fill(board.Zones())
pcbnew.SaveBoard(PCB, board)
print('saved', PCB)
