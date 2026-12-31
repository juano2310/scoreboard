import os, datetime
import symlib, parts as P
U = P.U

out = []
def fnt(hide=False, justify=None):
    j = f' (justify {justify})' if justify else ''
    return f'(effects (font (size 1.27 1.27)){j}{" hide" if hide else ""})'

def inst(ref, unit=1):
    return f'(instances (project "{P.PROJECT}" (path "/{P.ROOT}" (reference "{ref}") (unit {unit}))))'

def symbol(lib_id, ref, value, x, y, rot=0, footprint='', fields=None, pins=(), power=False, mirror=None, refat=None, valat=None):
    uid = U('sym-' + ref)
    m = f' (mirror {mirror})' if mirror else ''
    s = [f'  (symbol (lib_id "{lib_id}") (at {x:.2f} {y:.2f} {rot}){m} (unit 1)',
         f'    (in_bom {"no" if power else "yes"}) (on_board {"no" if power else "yes"}) (dnp no)',
         f'    (uuid {uid})']
    if power:
        s.append(f'    (property "Reference" "{ref}" (at {x:.2f} {y:.2f} 0) {fnt(hide=True)})')
        vy = y + 3.81 if value == 'GND' else y - 3.81
        s.append(f'    (property "Value" "{value}" (at {x:.2f} {vy:.2f} 0) {fnt()})')
        s.append(f'    (property "Footprint" "" (at {x:.2f} {y:.2f} 0) {fnt(hide=True)})')
        s.append(f'    (property "Datasheet" "" (at {x:.2f} {y:.2f} 0) {fnt(hide=True)})')
    else:
        rx, ry = refat or (x + 2.54, y - 6.35)
        vx, vy = valat or (x + 2.54, y - 4.45)
        s.append(f'    (property "Reference" "{ref}" (at {rx:.2f} {ry:.2f} 0) {fnt(justify="left")})')
        s.append(f'    (property "Value" "{value}" (at {vx:.2f} {vy:.2f} 0) {fnt(justify="left")})')
        s.append(f'    (property "Footprint" "{footprint}" (at {x:.2f} {y:.2f} 0) {fnt(hide=True)})')
        s.append(f'    (property "Datasheet" "~" (at {x:.2f} {y:.2f} 0) {fnt(hide=True)})')
        for k, v in (fields or {}).items():
            s.append(f'    (property "{k}" "{v}" (at {x:.2f} {y:.2f} 0) {fnt(hide=True)})')
    for pn in pins:
        s.append(f'    (pin "{pn}" (uuid {U("pin-" + ref + "-" + pn)}))')
    s.append(f'    {inst(ref)}')
    s.append('  )')
    out.append('\n'.join(s))

def label(name, x, y, left=False):
    rot, just = (180, 'right bottom') if left else (0, 'left bottom')
    out.append(f'  (label "{name}" (at {x:.2f} {y:.2f} {rot}) (fields_autoplaced) {fnt(justify=just)} (uuid {U(f"lbl-{name}-{x}-{y}")}))')

def wire(*pts):
    for (x0, y0), (x1, y1) in zip(pts[:-1], pts[1:]):
        out.append(f'  (wire (pts (xy {x0:.2f} {y0:.2f}) (xy {x1:.2f} {y1:.2f})) (stroke (width 0) (type default)) (uuid {U(f"w-{x0}-{y0}-{x1}-{y1}")}))')

def text(t, x, y):
    t = t.replace('"', '\\"')
    out.append(f'  (text "{t}" (at {x:.2f} {y:.2f} 0) {fnt(justify="left bottom")} (uuid {U("txt-" + t[:20] + str(y))}))')

pwr_n = [0]
def pwr(kind, x, y):
    pwr_n[0] += 1
    ref = f'#PWR{pwr_n[0]:02d}' if kind != 'PWR_FLAG' else f'#FLG{pwr_n[0]:02d}'
    symbol(f'power:{kind}', ref, kind, x, y, pins=('1',), power=True)

def pin_xy(lib_id, num, X, Y):
    lib, name = lib_id.split(':')
    px, py, _, _ = symlib.pins(lib, name)[num]
    return X + px, Y - py

# ---------------- placement (1.27 mm grid) ----------------
G = 1.27
UX, UY = 100 * G, 70 * G                # U1
CX, CY = 80 * G, 70 * G                 # C1
RX, RY = (92 * G, 102 * G), 100 * G     # R1, R2
JX, JY = 56 * G, 70 * G                 # J1, with J2 below it (J2 mirrored: GND is at the bottom on both)
SWX = 130 * G
SWY = [56 * G, 68 * G, 80 * G, 92 * G]

def pin_xy_m(lib_id, num, X, Y, mirror_x=False):
    lib, name = lib_id.split(':')
    px, py, _, _ = symlib.pins(lib, name)[num]
    if mirror_x: py = -py
    return X + px, Y - py

for ref, (lib_id, value, fp, extra) in P.PARTS.items():
    lib, name = lib_id.split(':')
    pins = sorted(symlib.pins(lib, name).keys(), key=lambda q: (not q.isdigit(), int(q) if q.isdigit() else 0))
    mir = None
    if ref == 'U1':
        X, Y = UX, UY; refat, valat = (X + 3.81, Y - 10.16), (X + 3.81, Y - 8.89)
    elif ref == 'C1':
        X, Y = CX, CY; refat, valat = (X + 2.54, Y - 1.27), (X + 2.54, Y + 1.27)
    elif ref in ('R1', 'R2'):
        X, Y = RX[int(ref[1]) - 1], RY; refat, valat = (X + 2.54, Y - 2.54), (X + 2.54, Y)
    elif ref == 'J1':
        X, Y = JX, JY; refat, valat = (X + 3.81, Y - 5.08), (X + 3.81, Y - 2.54)
    elif ref == 'J2':
        X, Y = JX, JY + 30.48; mir = 'x'; refat, valat = (X + 3.81, Y - 5.08), (X + 3.81, Y - 2.54)
    else:
        X, Y = SWX, SWY[int(ref[2]) - 1]; refat, valat = (X - 2.54, Y - 6.35), (X - 2.54, Y - 4.45)
    symbol(lib_id, ref, value, X, Y, footprint=fp, fields=extra, pins=pins, mirror=mir, refat=refat, valat=valat)
    for pn in pins:
        net = P.NETS[ref][pn]
        x, y = pin_xy_m(lib_id, pn, X, Y, mirror_x=(mir == 'x'))
        if ref in ('J1', 'J2') and net == '+3V3':
            wire((x, y), (x - 5.08, y), (x - 5.08, y - 7.62)); pwr('+3V3', x - 5.08, y - 7.62)
        elif net == 'GND':
            pwr('GND', x, y)
        elif net == '+3V3':
            pwr('+3V3', x, y)
        else:
            left = (ref == 'U1' and pn in ('6', '7')) or ref in ('J1', 'J2') or ref.startswith('SW')
            label(net, x, y, left=left)

# power flags on C1's supply pins
c1p, c1g = pin_xy_m('Device:C', '1', CX, CY), pin_xy_m('Device:C', '2', CX, CY)
wire(c1p, (c1p[0] - 10.16, c1p[1])); pwr('PWR_FLAG', c1p[0] - 10.16, c1p[1])
wire(c1g, (c1g[0] - 10.16, c1g[1])); pwr('PWR_FLAG', c1g[0] - 10.16, c1g[1])

text('J1 and J2 are one I2C bus: either board on either header. Driver board: SCL = IO45, SDA = IO46.', 50.8, 38 * G)
text('R1 and R2: the driver board pulls IO45 and IO46 down with 10 k each (its R59, R60), too strong for the internal pull-ups.', 50.8, 40 * G)
text('IO46 high at reset blocks USB flashing: unplug the cable for it. IO45 is ignored, eFuse sets VDD_SPI in the WROOM-2 module.', 50.8, 42 * G)
text('PCA9536 address 0x41. Inputs read 0 when pressed (internal 100k pull-ups, switches to GND).', 50.8, 44 * G)
text('IO0 left button, IO1 bar left switch, IO2 bar right switch, IO3 right button.', 50.8, 46 * G)
text('ESP32-C6 SuperMini (address 0x42): SDA = 20, SCL = 19. It is powered from 3V3 on the same header.', 50.8, 48 * G)

libs = []
for lib_id in sorted(set([v[0] for v in P.PARTS.values()] + ['power:GND', 'power:+3V3', 'power:PWR_FLAG'])):
    lib, name = lib_id.split(':')
    libs.append(symlib.get_symbol(lib, name))

doc = f'''(kicad_sch (version 20230121) (generator eeschema)

  (uuid {P.ROOT})

  (paper "A4")

  (title_block
    (title "Scoreboard button board")
    (date "{datetime.date(2026, 12, 31).isoformat()}")
    (rev "4")
    (comment 1 "4 tactile switches on a PCA9536 I2C expander, 2 GPIO pins")
  )

  (lib_symbols
{chr(10).join(libs)}
  )

{chr(10).join(out)}

  (sheet_instances
    (path "/" (page "1"))
  )
)
'''
os.makedirs(P.PROJECT, exist_ok=True)
open(f'{P.PROJECT}/{P.PROJECT}.kicad_sch', 'w').write(doc)
print('schematic written', len(doc))
