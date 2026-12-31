"""
Scoreboard case for Waveshare RGB-Matrix-P4-64x32 (256 x 128 x 14 mm)
+ Waveshare ESP32-S3-RGB-Matrix driver board (50 x 42 mm, plugs onto HUB75 IN).

USB-C socket facing out the back, recessed in a cable groove that runs to the bottom edge.
v4: the four switches solder to a strip PCB (PCA9536 I2C expander) that sits flat under the top wall.
Parametric CadQuery model.  Run:  python3 scoreboard_case.py
Outputs STL (print orientation) + STEP (assembled) into ./out

Global frame (assembled):  X = width, Y = depth (0 = front), Z = height (0 = bottom)
"""
import math
import os
import cadquery as cq

# ----------------------------------------------------------------------------
# Parameters (mm)
# ----------------------------------------------------------------------------
# LED panel
PW, PH, PD = 256.0, 128.0, 14.0
CLR = 0.4                      # clearance per side around the panel
PKW, PKH = PW + 2 * CLR, PH + 2 * CLR
PKD = PD + 0.4                 # pocket depth for the panel

# Shell
S = 4.0                        # side wall
T = 9.5                        # top band (in front of / around the panel)
B = 9.5                        # bottom band
LIP_T = 1.2                    # front retaining lip thickness
LIP_OV = 1.1                   # lip overlap measured from pocket wall (0.7 on the panel)
TOPW = 5.8                     # top wall behind the panel (electronics bay)
BOTW = 5.8                     # bottom wall behind the panel: same as the top wall, so the back
                               # cover fits either way up (cable groove down, or up)
DB = 43.0                      # body depth
CT = 3.0                       # back cover thickness
D = DB + CT
W = PKW + 2 * S
H = PKH + T + B
RC = 4.0                       # outer corner radius
Y_BAY = LIP_T + PKD            # where the electronics bay starts
Z_PT = B + PKH                 # top of the panel pocket

# Back cover screws: M3 flat-head screws thread straight into the plastic
COVER_PILOT_D = 2.7
COVER_PILOT_DEPTH = 12.0
BX = W / 2 - S - 4.5           # corner boss X
TOP_BOSS_X = [-BX, -40.0, 40.0, BX]   # same pattern top and bottom: the cover can be turned 180 degrees
BOT_BOSS_X = [-BX, -40.0, 40.0, BX]
ZI_T = H - 5.5                 # insert axis height, top row
ZI_B = 5.5                     # bottom row, mirror of the top row

# Buttons: 12x12x7.3 mm tactile switches dropped in from the top
BTN_Y = D / 2                  # buttons centred on the top face
RB_X = 104.0                   # round button centres (+/-)
RB_R = 15.0                    # round button radius
BAR_L, BAR_W = 132.0, 22.0     # long bar (pill)
BAR_SW_X = 40.0                # bar switch centres (+/-)
BAR_PIN_X = 56.0               # bar guide pin centres (+/-)
RB_PIN_DX = 12.0               # round button guide pin offset (+/-), clear of the PCB switch pads
RECESS = 1.2                   # bevelled recess depth around each button
CAP_GAP = 0.5                  # radial clearance cap/recess
SW_BODY = 12.4                 # switch pocket (X)
SW_BODY_Y = 13.8               # switch pocket (Y, includes the legs)
SW_SEAT = 3.5                  # switch body height
SW_PLUNGER = 7.3               # seat -> plunger top
PIN_D = 5.0
PIN_HOLE_D = 5.5
PILOT_D = 2.5                  # M3 thread-forming pilot in the pins

# Button PCB (scoreboard_buttons KiCad project): 243 x 13.6 x 1.0 mm, flat against the underside
# of the top wall; switch legs pass through the pocket floor into it and are soldered underneath.
PCB_T = 1.0
PCB_HX, PCB_HY = 121.5, 6.8    # half length / half width
PCB_HOLE_D = 6.0               # PCB holes for the cap guide pins
PIN_GAP = 0.2                  # pin end below the PCB at rest
WASHER_T, WASHER_D = 0.5, 7.0  # metal M3 flat washer (DIN 125) bears on the PCB
HEAD_T, HEAD_D = 1.65, 5.7     # M3 button-head screw
# Two 4-pin 2.54 mm right-angle headers under a tab at the back of the board: J1 opens to the left (driver
# board), J2 to the right (ESP32-C6). They lie flat under the board, so the panel still slides in below them,
# and their solder joints end in this pocket in the underside of the top wall. The pocket also fits board v2,
# which had one JST-SH connector on its top side there.
HDR_CX = 80.0
HDR_POCKET = (HDR_CX - 5.5, HDR_CX + 5.5, BTN_Y + 1.4, BTN_Y + 14.0, 3.6)   # x0, x1, y0, y1, depth
HDR_DX = 2.5                   # the pin rows are this far left and right of HDR_CX
HDR_Y0 = BTN_Y + 5.38          # the GND pin; the others follow every 2.54 mm to the back
PCB_TAB = (73.2, 86.8, BTN_Y + 14.4)   # x0, x1, back edge

# Tripod: 1/4"-20 heat-set insert pressed in from underneath.
# The hole runs through the 9.5 mm bottom block, so inserts up to 9.5 mm long sit flush.
TRIPOD_INSERT_D = 8.0          # hole for the insert
TRIPOD_Y = D / 2               # thread centre from the front (centred)

# Side ribs. They run parallel to the layers when the body prints on its front, so the grooves have
# sides at 45 degrees: with square grooves the first layer of every rib hangs in the air and sags.
GROOVE_FLOOR = 0.5             # flat at the bottom of a groove
GROOVE_D = 0.8                 # depth; the groove is GROOVE_FLOOR + 2 x GROOVE_D wide at the surface
GROOVE_PITCH, GROOVE_Y0, GROOVE_N = 3.6, 5.2, 11      # Y0: middle of the first groove

# Feet: four clear push-in silicone "tusk" feet, the "5 mm" size, as on the screw dispenser and Tap Deck.
# The stem goes through a 3 mm base and its barbs catch on the inside. A 5.0 mm hole in a 3 mm base
# holds them well on the printed Tap Deck.
FOOT_HOLE = 5.0                # stem hole. fit_test_ribs_and_feet.stl tries 4.4 to 5.0 if yours is loose
FOOT_BARB = 4.9                # barbs, for the check
FOOT_BASE = 3.0                # wall left under the barbs
FOOT_POCKET = 7.5              # room for the barbs behind that wall
FOOT_HEAD_D, FOOT_HEAD_H, FOOT_STEM = 8.5, 3.0, 7.5
FOOT_X, FOOT_Y = [-105.0, 105.0], [6.5, 36.5]

# USB-C, centred low on the back. The socket faces OUT THE BACK, at the floor of a groove that
# is open at the back and at the bottom edge. A right-angle plug sits inside the groove with its
# cable running down and out of the bottom, so the case hangs flat on a wall.
# The socket lies flat (long side horizontal). The plug for it is the "up / down" kind, whose cable
# leaves across the flat side of the connector. The groove is wide around the plug and narrows to the
# notch that the body has in its bottom and top walls.
# The socket slides in a tunnel behind the groove; an M3x6 screw from above clamps it, so you
# set how far out it sits: flush with the groove floor (short socket) or further out (long one).
USB_X, USB_Z = 0.0, 25.0
SOCK_W, SOCK_H = 12.5, 6.8     # socket barrel: SOCK_W is across, SOCK_H is vertical
SOCK_CLR = 0.35                # clearance per side
SOCK_R = 2.0                   # tunnel corner radius
SOCK_WALL = 2.4                # holder walls
SOCK_SIDE = 3.5                # holder wall on top, the clamp screw threads into it
SOCK_LEN = 8.0                 # holder length behind the groove floor
USB_W, USB_H = SOCK_W + 2 * SOCK_CLR, SOCK_H + 2 * SOCK_CLR
CH_W = 11.0                    # groove width at the exit, and of the notches in the body
CH_PLUG_W = 16.0               # groove width around the plug: heads up to 14 mm wide
CH_NECK = 7.5                  # the groove widens from here up, at 45 degrees
CH_D = 9.5                     # groove depth from the back face: heads that stick out up to 9 mm
CH_TOP = USB_Z + 5.5           # top of the groove
CH_WALL = 2.0                  # groove walls and floor inside the case
CH_CHAMF = 1.0                 # 45 degree corners along the groove floor
Y_CH = D - CH_D                # groove floor
SOCK_SCREW_Y = Y_CH - CH_WALL - SOCK_LEN / 2

# Wall mount: two keyhole slots in the back cover. The screw head goes in through the round
# hole, the case drops onto the shanks; a closed pocket behind each slot holds the head.
KEY_X = [-50.0, 50.0]          # 100 mm apart
KEY_Z = 112.0                  # centre of the entry hole; the slot runs up from here
KEY_HEAD_D = 9.5               # entry hole (screw heads up to ~9 mm)
KEY_SLOT_W = 4.6               # slot width (shanks up to ~4.5 mm)
KEY_TRAVEL = 9.0               # slot length above the entry hole centre
KEY_CAV_W = 10.5               # pocket width behind the plate
KEY_CAV_D = 4.0                # pocket depth behind the plate (screw head height up to ~3.5 mm)
KEY_WALL = 2.0

# Cover details
POST_X_TOP = [-100.0, -28.0, 28.0, 100.0]  # panel clamp posts, same along both edges (cover fits either way up)
POST_X_BOT = [-100.0, -28.0, 28.0, 100.0]  # centre left free for the USB-C holder
POST_GAP = 0.1                 # play between post tips and the panel back (add foam if loose)

# Driver board, as it sits on the panel's IN connector. X and Z were measured in a photo of the panel's
# back with the board on it, and agree with Waveshare's drawing of the board to about a millimetre.
DRV_X1, DRV_Z0 = 101.5, 42.0   # the edge with the USB-C sockets, and the lower edge
DRV_W, DRV_H = 50.0, 42.0
DRV_Y = 21.0                   # its back face: about 22 mm of room behind it
DRV_GPIO_X = DRV_X1 - 39.8     # the 4-pin GPIO connector, on the lower edge, opening down

# Zigbee board (optional): an ESP32-C6 SuperMini in a pocket on the inside of the back cover, against the
# rib of a panel clamp post, just below the driver board. There are two pockets, one for each way up the
# cover fits: the one below the driver board is the one to use, its open end is up.
# The board slides in from above, antenna down and USB up, components towards the cover, so its length does
# not matter: sellers give 22.5 to 27 mm. Its four pins (19, 20, 3V3, GND) carry a right-angle header that
# points away from the post, on the side without parts. A 2.5 mm cable tie around the board, in the slots of
# both walls, locks it. The cover prints lying on its outside, so the lips have a 45 degree underside.
ZB_POST_X = 100.0
ZB_W = 18.0                    # board width
ZB_W_CLR = 0.4                 # play in the width, taken up by the crush ribs
ZB_T_MAX = 1.8                 # groove for the board's edges: boards of 1.0 to 1.6 mm
ZB_CRUSH = 0.35                # height of the crush ribs
ZB_LIP = 1.0                   # how far the lips reach over the edges
ZB_PARTS = 3.3                 # tallest part on the board: the USB-C socket
ZB_WALL = 2.4                  # wall on the side of the wires; the other one joins the rib of the post
ZB_WIRES_Z = 10.2              # the wall beside the header ends here, above the floor
ZB_TIE_Z, ZB_TIE_W = 3.6, 3.2  # slots for the cable tie around the board: height above the floor, width
ZB_TALL_Z = 20.0               # the other wall


# ----------------------------------------------------------------------------
# Helpers
# ----------------------------------------------------------------------------
def box(x0, x1, y0, y1, z0, z1):
    return (cq.Workplane("XY").box(x1 - x0, y1 - y0, z1 - z0, centered=False)
            .translate((x0, y0, z0)))


def cyl_z(x, y, z0, z1, r):
    return cq.Workplane("XY").circle(r).extrude(z1 - z0).translate((x, y, z0))


def cyl_y(x, z, y0, y1, r):
    # XZ workplane normal is -Y, so a negative extrude runs toward +Y
    return (cq.Workplane("XZ").center(x, z).circle(r).extrude(-(y1 - y0))
            .translate((0, y0, 0)))


def rrect_y(x, z, y0, y1, w, h, r):
    """Rounded rectangle prism along Y."""
    return box(x - w / 2, x + w / 2, y0, y1, z - h / 2, z + h / 2).edges("|Y").fillet(r)


def teardrop_z(x, y, z0, z1, r):
    """Cylinder along Z with a 45 degree peak towards +Y, so it prints without support on the front face."""
    k = r / math.sqrt(2)
    peak = (cq.Workplane("XY").polyline([(x - k, y + k), (x, y + 2 * k), (x + k, y + k), (x, y)]).close()
            .extrude(z1 - z0).translate((0, 0, z0)))
    return cyl_z(x, y, z0, z1, r).union(peak)


def make_feet_mock():
    """The four feet pushed home: heads under the case, barbed stems inside."""
    m = None
    for fx in FOOT_X:
        for fy in FOOT_Y:
            f = cyl_z(fx, fy, -FOOT_HEAD_H, 0.0, FOOT_HEAD_D / 2).union(cyl_z(fx, fy, -0.01, FOOT_BASE + 0.1, FOOT_HOLE / 2 - 0.05))
            f = f.union(cyl_z(fx, fy, FOOT_BASE, FOOT_STEM, FOOT_BARB / 2))
            m = f if m is None else m.union(f)
    return m


def cyl_x(y, z, x0, x1, r):
    return cq.Workplane("YZ").center(y, z).circle(r).extrude(x1 - x0).translate((x0, 0, 0))


def socket_mock(length=13.0, out=0.0):
    """Stand-in for the USB-C socket barrel; out = how far its face sits out from the groove floor."""
    return rrect_y(USB_X, USB_Z, Y_CH + out - length, Y_CH + out, SOCK_W, SOCK_H, SOCK_R)


def make_usb_plug_mock(width=14.0, out=8.5):
    """Right-angle USB-C plug in the recessed socket, cable running down the groove."""
    y0 = Y_CH + 0.2
    head = box(USB_X - width / 2, USB_X + width / 2, y0, y0 + out, USB_Z - 14.5, USB_Z + 4.5)
    head = head.edges("|Y").fillet(2.5)
    yc = y0 + out / 2
    relief = cyl_z(USB_X, yc, USB_Z - 22.0, USB_Z - 14.4, 2.6)
    cable = cyl_z(USB_X, yc, -90.0, USB_Z - 21.9, 2.0)
    return head.union(relief).union(cable)


def clamp_screw_mock():
    z1 = USB_Z + USB_H / 2 + SOCK_SIDE
    return cyl_z(USB_X, SOCK_SCREW_Y, z1, z1 + 1.65, 2.85).union(cyl_z(USB_X, SOCK_SCREW_Y, z1 - 6.0, z1 + 0.01, 1.5))


def button_sites():
    """(x, kind) of every tactile switch."""
    return [(-RB_X, "round"), (RB_X, "round"), (-BAR_SW_X, "bar"), (BAR_SW_X, "bar")]


def pin_sites():
    pts = []
    for sx in (-1, 1):
        pts += [sx * RB_X - RB_PIN_DX, sx * RB_X + RB_PIN_DX, sx * BAR_PIN_X]
    return pts


def boss_blocks():
    """Solid blocks that live in the top/bottom bands behind the panel."""
    blocks = []
    for x in TOP_BOSS_X:
        blocks.append((x - 4.5, x + 4.5, Z_PT, H - TOPW))
    for x in BOT_BOSS_X:
        blocks.append((x - 4.5, x + 4.5, BOTW, B))
    return blocks


TRIPOD_BLOCK_Y1 = TRIPOD_Y + 8.0   # tripod block ends here (the USB-C holder sits above it)


# ----------------------------------------------------------------------------
# Body
# ----------------------------------------------------------------------------
def make_body():
    b = box(-W / 2, W / 2, 0, DB, 0, H).edges("|Y").fillet(RC)
    b = b.faces("<Y").edges().chamfer(0.8)

    # front window with a small bevel so the lip does not shade the edge LEDs
    ow, oh = PKW - 2 * LIP_OV, PKH - 2 * LIP_OV
    zc = B + PKH / 2
    b = b.cut(box(-ow / 2, ow / 2, -1, LIP_T + 0.01, zc - oh / 2, zc + oh / 2))
    bevel = (cq.Workplane("XZ").center(0, zc).rect(ow + 1.2, oh + 1.2)
             .extrude(-0.6, taper=45))
    b = b.cut(bevel)

    # panel pocket + electronics bay (bay is taller than the panel so bosses,
    # the tripod block and the switches sit outside the panel's insertion path)
    b = b.cut(box(-PKW / 2, PKW / 2, LIP_T, Y_BAY + 0.01, B, Z_PT))
    b = b.cut(box(-PKW / 2, PKW / 2, Y_BAY, DB + 1, BOTW, H - TOPW))
    pcb_back = BTN_Y + PCB_HY + 0.7
    for (x0, x1, z0, z1) in boss_blocks():
        y0 = pcb_back if z0 >= Z_PT - 0.01 else Y_BAY       # top blocks start behind the PCB
        blk = box(x0, x1, y0, DB, z0 - 0.01, z1 + 0.01)
        if z0 >= Z_PT - 0.01:
            # these start in mid-air when the body prints on its front: a 45 degree underside grows out of the wall
            t = z1 - z0
            blk = blk.cut(cq.Workplane("YZ").polyline([(y0 - 1, z1), (y0, z1), (y0 + t + 0.1, z0 - 0.1), (y0 - 1, z0 - 0.1)]).close()
                          .extrude(x1 - x0 + 2).translate((x0 - 1, 0, 0)))
        b = b.union(blk)
    b = b.union(box(-10.0, 10.0, Y_BAY, TRIPOD_BLOCK_Y1, BOTW - 0.01, B + 0.01))

    # pocket for the solder joints of the two headers
    x0, x1, y0, y1, dp = HDR_POCKET
    b = b.cut(box(x0, x1, y0, y1, H - TOPW - 0.01, H - TOPW + dp))

    # pilot holes for the cover screws (M3 threads directly into the plastic)
    for x in TOP_BOSS_X:
        b = b.cut(cyl_y(x, ZI_T, DB - COVER_PILOT_DEPTH, DB + 1, COVER_PILOT_D / 2))
    for x in BOT_BOSS_X:
        b = b.cut(cyl_y(x, ZI_B, DB - COVER_PILOT_DEPTH, DB + 1, COVER_PILOT_D / 2))

    # --- top: bevelled recesses, switch pockets, guide pin holes ---
    zf = H - RECESS
    for sx in (-1, 1):
        rec = (cq.Workplane("XY").workplane(offset=zf).center(sx * RB_X, BTN_Y)
               .circle(RB_R + CAP_GAP).extrude(RECESS + 0.05, taper=-45))
        b = b.cut(rec)
    rec = (cq.Workplane("XY").workplane(offset=zf).center(0, BTN_Y)
           .slot2D(BAR_L + 2 * CAP_GAP, BAR_W + 2 * CAP_GAP)
           .extrude(RECESS + 0.05, taper=-45))
    b = b.cut(rec)

    z_seat = zf - SW_SEAT
    for (x, _) in button_sites():
        # switch turned 90 deg: the 12.5 mm leg spacing runs along X (matches the PCB)
        b = b.cut(box(x - SW_BODY_Y / 2, x + SW_BODY_Y / 2,
                      BTN_Y - SW_BODY / 2, BTN_Y + SW_BODY / 2, z_seat, zf + 0.01))
        for lx in (-6.25, 6.25):                     # leg slots (12.5 x 5.0 pattern)
            for ly in (-2.5, 2.5):
                b = b.cut(box(x + lx - 1.0, x + lx + 1.0,
                              BTN_Y + ly - 1.0, BTN_Y + ly + 1.0,
                              H - TOPW - 0.1, z_seat + 0.01))
    for x in pin_sites():
        b = b.cut(cyl_z(x, BTN_Y, H - TOPW - 0.1, zf + 0.01, PIN_HOLE_D / 2))

    # --- bottom: tripod heat-set insert hole (with a lead-in), feet recesses ---
    b = b.cut(cyl_z(0, TRIPOD_Y, -1, B + 1, TRIPOD_INSERT_D / 2))
    b = b.cut(cq.Solid.makeCone(TRIPOD_INSERT_D / 2 + 0.6, TRIPOD_INSERT_D / 2, 0.6,
                                cq.Vector(0, TRIPOD_Y, -0.01), cq.Vector(0, 0, 1)))
    for fx in FOOT_X:
        for fy in FOOT_Y:
            b = b.cut(cyl_z(fx, fy, -1, B + 1, FOOT_HOLE / 2))
            # the pocket ends in a 45 degree peak towards the back, which is up when the body prints
            b = b.cut(teardrop_z(fx, fy, FOOT_BASE, B + 1, FOOT_POCKET / 2))

    # notches at the back of the bottom and top walls: the USB-C cable groove runs out through
    # one of them, and a tab on the cover fills the other
    b = b.cut(box(USB_X - CH_W / 2, USB_X + CH_W / 2, Y_CH, DB + 1, -1, BOTW + 0.01))
    b = b.cut(box(-USB_X - CH_W / 2, -USB_X + CH_W / 2, Y_CH, DB + 1, H - TOPW - 0.01, H + 1))

    # --- side ribs ---
    for i in range(GROOVE_N):
        y = GROOVE_Y0 + i * GROOVE_PITCH
        f, w = GROOVE_FLOOR / 2, GROOVE_FLOOR / 2 + GROOVE_D + 0.5
        for sx in (-1, 1):
            xf, xo = sx * (W / 2 - GROOVE_D), sx * (W / 2 + 0.5)
            b = b.cut(cq.Workplane("XY").polyline([(xf, y - f), (xo, y - w), (xo, y + w), (xf, y + f)]).close()
                      .extrude(H + 2).translate((0, 0, -1)))
    return b


# ----------------------------------------------------------------------------
# Back cover
# ----------------------------------------------------------------------------
def _groove():
    """The cable groove: its outline from behind, and 45 degree corners along its floor."""
    w, v, k = CH_W / 2, CH_PLUG_W / 2, CH_CHAMF
    pts = [(-w, -12), (w, -12), (w, CH_NECK), (v, CH_NECK + v - w), (v, CH_TOP), (-v, CH_TOP), (-v, CH_NECK + v - w), (-w, CH_NECK)]
    face = lambda y: cq.Workplane("XZ", origin=(USB_X, y, 0)).polyline(pts).close()
    top = cq.selectors.BoxSelector((-20, -100, CH_TOP - 0.1), (20, 100, CH_TOP + 0.1), boundingbox=False)
    g = face(Y_CH + k).extrude(-(D + 2 - Y_CH - k)).edges("|Y").edges(top).fillet(2.5)
    return g.union(g.faces("<Y").wires().toPending().workplane().extrude(k, taper=45))


def make_cover():
    c = box(-W / 2, W / 2, DB, D, 0, H).edges("|Y").fillet(RC)
    c = c.faces(">Y").edges().chamfer(1.0)

    # locating lip (segmented around bosses)
    g = 0.25
    lip_o = box(-PKW / 2 + g, PKW / 2 - g, DB - 2.5, DB + 0.01, BOTW + g, H - TOPW - g)
    lip_i = box(-PKW / 2 + g + 1.6, PKW / 2 - g - 1.6, DB - 3, DB + 1,
                BOTW + g + 1.6, H - TOPW - g - 1.6)
    lip = lip_o.cut(lip_i)
    for (x0, x1, z0, z1) in boss_blocks():
        lip = lip.cut(box(x0 - 0.5, x1 + 0.5, DB - 3, DB + 1, z0 - 1.5, z1 + 1.5))
    c = c.union(lip)

    # panel clamp posts (T section) pressing on the panel frame rim
    y0 = LIP_T + PD + POST_GAP
    for x in POST_X_TOP:
        c = c.union(box(x - 6, x + 6, y0, DB + 0.01, Z_PT - 4.5, Z_PT - 0.5))
        c = c.union(box(x - 1.2, x + 1.2, y0, DB + 0.01, Z_PT - 12.5, Z_PT - 4.4))
    for x in POST_X_BOT:
        c = c.union(box(x - 6, x + 6, y0, DB + 0.01, B + 0.5, B + 4.5))
        c = c.union(box(x - 1.2, x + 1.2, y0, DB + 0.01, B + 4.4, B + 12.5))

    # screw holes with countersinks
    sites = [(x, ZI_T) for x in TOP_BOSS_X] + [(x, ZI_B) for x in BOT_BOSS_X]
    for (x, z) in sites:
        c = c.cut(cyl_y(x, z, DB - 1, D + 1, 1.7))
        cone = cq.Solid.makeCone(3.25, 1.7, 1.55, cq.Vector(x, D + 0.01, z), cq.Vector(0, -1, 0))
        c = c.cut(cone)

    # dot grille: blind dimples for the look, through holes over the speaker
    blind, thru = [], []
    for i in range(4):
        z = 34.0 + i * 4.4
        for j in range(52):
            x = -112.2 + j * 4.4
            if abs(abs(x) - KEY_X[1]) < 8.0 and z < H - KEY_Z + KEY_HEAD_D / 2 + 1.5:
                continue                                  # keep clear of the lower keyholes
            (thru if abs(x) < 28 else blind).append((x, z))
    wp = cq.Workplane("XZ").workplane(offset=-(D + 0.01))
    c = c.cut(wp.pushPoints(blind).circle(1.1).extrude(0.6))
    c = c.cut(wp.pushPoints(thru).circle(1.1).extrude(CT + 1))

    # USB-C: groove open at the back and the bottom, socket tunnel through its floor,
    # holder behind it with a clamp-screw pilot from above
    hx = CH_PLUG_W / 2 + CH_WALL
    shell = box(USB_X - hx, USB_X + hx, Y_CH - CH_WALL, DB + 0.01, BOTW + 0.25, CH_TOP + CH_WALL)
    c = c.union(shell.edges("|Y").fillet(1.5))
    tx = USB_W / 2 + SOCK_WALL
    tz0, tz1 = USB_Z - USB_H / 2 - SOCK_WALL, USB_Z + USB_H / 2 + SOCK_SIDE
    holder = box(USB_X - tx, USB_X + tx, Y_CH - CH_WALL - SOCK_LEN, Y_CH - CH_WALL + 0.01, tz0, tz1)
    c = c.union(holder.edges("|Y").fillet(1.5))
    c = c.cut(_groove())
    c = c.cut(rrect_y(USB_X, USB_Z, Y_CH - CH_WALL - SOCK_LEN - 1, Y_CH + 0.01, USB_W, USB_H, SOCK_R))
    # The floor of the groove prints as a bridge. For its first two layers the tunnel is as wide as the groove,
    # so the edge below the socket is a straight line from wall to wall instead of a loop in mid-air.
    g = _groove()
    first = g.faces("<Y").wires().toPending().workplane().extrude(0.4)
    c = c.cut(first.intersect(box(-20, 20, Y_CH - 0.4, Y_CH + 0.01, USB_Z - USB_H / 2, 60)))
    c = c.cut(cyl_z(USB_X, SOCK_SCREW_Y, USB_Z + USB_H / 2 - 0.5, tz1 + 1, PILOT_D / 2))
    # keyhole slots for hanging on a wall: one pair for each way up. The pair that is on top is
    # the one in use; its slots run up from the entry holes.
    for kx in KEY_X:
        for (kz, up) in ((KEY_Z, 1), (H - KEY_Z, -1)):
            ze = kz + up * KEY_TRAVEL                      # closed end of the slot
            zc0, zc1 = min(kz, ze) - KEY_CAV_W / 2, max(kz, ze) + KEY_CAV_W / 2
            hood = box(kx - KEY_CAV_W / 2 - KEY_WALL, kx + KEY_CAV_W / 2 + KEY_WALL,
                       DB - KEY_CAV_D - KEY_WALL, DB + 0.01, zc0 - KEY_WALL, zc1 + KEY_WALL)
            c = c.union(hood.edges("|Y").fillet(KEY_CAV_W / 2 + KEY_WALL - 0.01))
            cav = box(kx - KEY_CAV_W / 2, kx + KEY_CAV_W / 2, DB - KEY_CAV_D, DB + 0.02, zc0, zc1)
            c = c.cut(cav.edges("|Y").fillet(KEY_CAV_W / 2 - 0.01))
            c = c.cut(cyl_y(kx, kz, DB - 1, D + 1, KEY_HEAD_D / 2))
            c = c.cut(box(kx - KEY_SLOT_W / 2, kx + KEY_SLOT_W / 2, DB - 1, D + 1, min(kz, ze), max(kz, ze)))
            c = c.cut(cyl_y(kx, ze, DB - 1, D + 1, KEY_SLOT_W / 2))

    # pockets for the ESP32-C6, one for each way up
    pocket = make_zigbee_pocket()
    c = c.union(pocket).union(flip(pocket))

    # tab that fills the body's unused groove notch, on the edge opposite the groove
    t = 0.15
    c = c.union(box(-USB_X - CH_W / 2 + t, -USB_X + CH_W / 2 - t, Y_CH + t, DB + 0.01, H - TOPW + t, H))

    return c


# ----------------------------------------------------------------------------
# Button caps (local frame: z = 0 is the case top surface)
# ----------------------------------------------------------------------------
PLUNGER_TOP = -RECESS - SW_SEAT + SW_PLUNGER       # +2.6
SKIRT_BOT = -RECESS + 0.8                          # 0.8 above recess floor
PIN_BOT = -(TOPW + PCB_T + PIN_GAP)                # just below the button PCB


def _pins(cap, xs, z_top):
    for x in xs:
        cap = cap.union(cyl_z(x, 0, PIN_BOT, z_top + 0.01, PIN_D / 2))
        cap = cap.cut(cyl_z(x, 0, PIN_BOT - 0.01, PIN_BOT + 8.0, PILOT_D / 2))
    return cap


def make_round_cap(top=6.5, plate=2.0, wall=1.6):
    c = cq.Workplane("XY").workplane(offset=SKIRT_BOT).circle(RB_R).extrude(top - SKIRT_BOT)
    c = c.faces(">Z").edges().chamfer(1.0)
    c = c.cut(cq.Workplane("XY").workplane(offset=SKIRT_BOT - 0.01).circle(RB_R - wall)
              .extrude(top - plate - SKIRT_BOT + 0.01))
    c = c.union(cyl_z(0, 0, PLUNGER_TOP, top - plate + 0.01, 4.5))
    return _pins(c, [-RB_PIN_DX, RB_PIN_DX], top - plate)


def make_bar_cap(top=5.0, plate=2.0, wall=1.6):
    c = (cq.Workplane("XY").workplane(offset=SKIRT_BOT).slot2D(BAR_L, BAR_W)
         .extrude(top - SKIRT_BOT))
    c = c.faces(">Z").edges().chamfer(1.0)
    c = c.cut(cq.Workplane("XY").workplane(offset=SKIRT_BOT - 0.01)
              .slot2D(BAR_L - 2 * wall, BAR_W - 2 * wall)
              .extrude(top - plate - SKIRT_BOT + 0.01))
    for sx in (-1, 1):
        c = c.union(cyl_z(sx * BAR_SW_X, 0, PLUNGER_TOP, top - plate + 0.01, 4.5))
    # stiffening rib between the two switches
    c = c.union(box(-BAR_SW_X + 9, BAR_SW_X - 9, -0.8, 0.8, 0.2, top - plate + 0.01))
    return _pins(c, [-BAR_PIN_X, BAR_PIN_X], top - plate)


def make_washer():
    return (cq.Workplane("XY").circle(4.5).circle(1.65).extrude(1.2))


def pcb_to_case(x, y):
    """KiCad board coords (origin board centre, +y toward the front) -> case X, Y."""
    return x, BTN_Y - y


def make_pcb_mock(with_parts=True):
    z0 = H - TOPW - PCB_T
    pcb = box(-PCB_HX, PCB_HX, BTN_Y - PCB_HY, BTN_Y + PCB_HY, z0, H - TOPW)
    pcb = pcb.union(box(PCB_TAB[0], PCB_TAB[1], BTN_Y, PCB_TAB[2], z0, H - TOPW))
    for x in pin_sites():
        pcb = pcb.cut(cyl_z(x, BTN_Y, z0 - 1, H - TOPW + 1, PCB_HOLE_D / 2))
    if not with_parts:
        return pcb
    # U1 SOIC-8 and C1 0805 on the underside, solder joints of the switch legs
    ux, uy = pcb_to_case(68.0, 0.0)
    pcb = pcb.union(box(ux - 2.45, ux + 2.45, uy - 3.0, uy + 3.0, z0 - 1.75, z0))
    cx, cy = pcb_to_case(68.0, 4.6)
    pcb = pcb.union(box(cx - 1.0, cx + 1.0, cy - 0.63, cy + 0.63, z0 - 0.6, z0))
    for (x, _) in button_sites():
        for lx in (-6.25, 6.25):
            for ly in (-2.5, 2.5):
                pcb = pcb.union(cyl_z(x + lx, BTN_Y + ly, z0 - 1.6, z0, 1.0))
    # the headers and, on the top side, their pins with the solder around them
    zt = H - TOPW
    for sx in (-1, 1):
        x = HDR_CX + sx * HDR_DX
        pcb = pcb.union(sided(x, sx, 1.5, 4.04, HDR_Y0 - 1.27, HDR_Y0 + 8.89, z0 - 2.54, z0))
        for i in range(4):
            y = HDR_Y0 + 2.54 * i
            pcb = pcb.union(sided(x, sx, -0.32, 10.04, y - 0.32, y + 0.32, z0 - 1.59, z0 - 0.95))
            pcb = pcb.union(cyl_z(x, y, zt - 0.01, zt + 0.9, 0.85)).union(cyl_z(x, y, z0 - 1.5, zt + 2.6, 0.4))
    return pcb


def sided(x, sx, a, b, y0, y1, z0, z1):
    """A box from a to b away from x, to the left (sx = -1) or to the right (sx = 1)."""
    return box(min(x + sx * a, x + sx * b), max(x + sx * a, x + sx * b), y0, y1, z0, z1)


def make_header_plugs(right=True, wire=6.0):
    """Ordinary 4-way 2.54 mm sockets (14 mm long) on the headers, and the wires straight behind them."""
    z0 = H - TOPW - PCB_T
    out = None
    for sx in ((-1, 1) if right else (-1,)):
        x = HDR_CX + sx * HDR_DX
        p = sided(x, sx, 4.05, 18.05, HDR_Y0 - 1.27, HDR_Y0 + 8.89, z0 - 2.55, z0 - 0.01)
        for i in range(4):
            y = HDR_Y0 + 2.54 * i
            p = p.cut(sided(x, sx, 4.0, 10.1, y - 0.33, y + 0.33, z0 - 1.6, z0 - 0.94))
            p = p.union(sided(x, sx, 18.0, 18.05 + wire, y - 0.7, y + 0.7, z0 - 2.0, z0 - 0.6))
        out = p if out is None else out.union(p)
    return out


def make_switch_mocks():
    """12x12 switch bodies seated on the pocket floor, plungers up to the cap stems."""
    z_seat = H - RECESS - SW_SEAT
    out = None
    for (x, _) in button_sites():
        s = box(x - 6.0, x + 6.0, BTN_Y - 6.0, BTN_Y + 6.0, z_seat, z_seat + SW_SEAT)
        s = s.union(cyl_z(x, BTN_Y, z_seat + SW_SEAT, H + PLUNGER_TOP - 0.05, 1.9))
        out = s if out is None else out.union(s)
    return out


def make_retainer_mocks():
    """Metal washer + button-head screw under each cap pin (caps at rest)."""
    zp = H + PIN_BOT
    out = None
    for x in pin_sites():
        r = cyl_z(x, BTN_Y, zp - WASHER_T, zp, WASHER_D / 2)
        r = r.union(cyl_z(x, BTN_Y, zp - WASHER_T - HEAD_T, zp - WASHER_T, HEAD_D / 2))
        out = r if out is None else out.union(r)
    return out


def make_wall_screw_mocks():
    """Pan-head wall screws (9 mm head, 3.3 mm tall, 4.2 mm shank) sitting at the top of each slot."""
    out = None
    for kx in KEY_X:
        z = KEY_Z + KEY_TRAVEL
        s = cyl_y(kx, z, DB - 3.3, DB - 0.05, 4.5).union(cyl_y(kx, z, DB - 0.05, D + 8, 2.1))
        out = s if out is None else out.union(s)
    return out


def flip(shape):
    """The same part turned 180 degrees about the front-to-back axis: the cover fitted groove-up."""
    return shape.rotate((0, 0, H / 2), (0, 1, H / 2), 180)


def make_zigbee_pocket():
    """What the back cover gets for the ESP32-C6: floor, two walls with lips and a slot, a bar to tie the wires to."""
    x, yt, z = zigbee_board_place()                        # yt: component face of the board
    x0, x1 = x - ZB_W_CLR / 2, x + ZB_W + ZB_W_CLR / 2
    yb = yt - ZB_T_MAX                                     # back of the groove for the board's edges
    ylip = yb - ZB_LIP - 0.8                               # top of the lips
    rib = ZB_POST_X - 1.2
    y1 = DB + 0.01

    def side(xw, s, out, top):
        """One wall: a ledge under the board's edge, the groove, and the lip. s: towards the board."""
        p = [(xw - s * out, y1), (xw + s * ZB_LIP, y1), (xw + s * ZB_LIP, yt), (xw, yt), (xw, yb),
             (xw + s * ZB_LIP, yb - ZB_LIP), (xw + s * ZB_LIP, ylip), (xw - s * out, ylip)]
        w = cq.Workplane("XY", origin=(0, 0, z - 0.01)).polyline(p).close().extrude(top + 0.01)
        # crush ribs, so that no board rattles: one on the wall, one on the ledge
        ym = (yt + yb) / 2 + 0.25
        w = w.union(cq.Workplane("XY", origin=(0, 0, z)).polyline([(xw - s * 0.1, ym - 0.5), (xw + s * ZB_CRUSH, ym), (xw - s * 0.1, ym + 0.5)]).close().extrude(top - 2.5))
        xm = xw + s * 0.5
        w = w.union(cq.Workplane("XY", origin=(0, 0, z)).polyline([(xm - 0.45, yt + 0.1), (xm, yt - ZB_CRUSH), (xm + 0.45, yt + 0.1)]).close().extrude(top - 2.5))
        # lead-in at the open end
        cut = (cq.Workplane("XZ", origin=(0, ylip - 1, 0)).polyline([(xw - s * 0.01, z + top - 1.2), (xw - s * 0.9, z + top + 0.01), (xw + s * 0.1, z + top + 0.01), (xw + s * 0.1, z + top - 1.2)]).close()
               .extrude(-(yt - ylip + 1)))
        return w.cut(cut)

    c = side(x0, 1, ZB_WALL, ZB_WIRES_Z).union(side(x1, -1, rib + 0.05 - x1, ZB_TALL_Z))
    c = c.union(box(x0 - ZB_WALL, rib + 0.05, ylip, y1, z - 1.75, z))          # the floor stands on the post
    # slots for a cable tie around the board. It goes in first, then the board slides through it
    zt = z + ZB_TIE_Z
    c = c.cut(box(x0 - ZB_WALL - 1, x0 + ZB_LIP + 0.1, ylip - 1, DB, zt, zt + ZB_TIE_W))
    c = c.cut(box(x1 - ZB_LIP - 0.1, x1 + 1.8, ylip - 1, DB, zt, zt + ZB_TIE_W))
    # a bar to tie the wires to, on their way up from the plugs: the tie goes under it
    bx, bz = x + 1.38 - 18.04 - 1.5, z + 34.0
    c = c.union(box(bx - 4.0, bx, DB - 2.95, y1, bz, bz + 8.0).cut(box(bx - 5, bx + 1, DB - 1.7, DB + 1, bz + 2.0, bz + 6.0)))
    return c


def zigbee_board_place():
    """x0 (edge with the soldered pins), component face y, z of the lower (antenna) end."""
    return (ZB_POST_X - 1.2 - 2.75 - ZB_W - ZB_W_CLR / 2, DB - ZB_PARTS - 0.7, B + 4.55 + 1.6)


def make_zigbee_mock(length=26.0, thick=1.2, header="inside", tie=True):
    """ESP32-C6 SuperMini: board, USB-C socket at the top, parts, the right-angle header on its pins with the
    plugs and the first bit of wire, and the cable tie. header: "inside" (the side without parts) or "plate"."""
    x, yt, z = zigbee_board_place()
    m = box(x, x + ZB_W, yt - thick, yt, z, z + length)
    m = m.union(box(x + ZB_W / 2 - 4.5, x + ZB_W / 2 + 4.5, yt - 0.01, yt + 3.2, z + length - 6.0, z + length + 1.5))
    m = m.union(box(x + 3.0, x + ZB_W - 3.0, yt - 0.01, yt + 1.6, z + 1.0, z + length - 6.5))
    xp, s = x + 1.38, -1 if header == "inside" else 1
    yh = yt - thick if s < 0 else yt                       # the face the header sits on
    ys = lambda a, b: sorted((yh + s * a, yh + s * b))
    top = z + length / 2 + 4.5 * 2.54                      # the 5V pin; GND, 3V3, 20 and 19 follow below it
    z0, z1 = top - 4 * 2.54 - 1.27, top - 2.54 + 1.27
    m = m.union(box(xp - 4.04, xp - 1.5, *ys(0, 2.54), z0, z1)).union(box(xp - 18.04, xp - 4.03, *ys(0.0, 2.55), z0, z1))
    for i in range(1, 5):
        zp = top - i * 2.54
        a, b = ys(-thick - 1.9, 1.6)
        m = m.union(cyl_y(xp, zp, a, b, 0.45)).union(cyl_y(xp, zp, yt - thick - 0.9, yt + 0.9, 0.9))
        m = m.union(box(xp - 1.6, xp + 0.32, *ys(0.95, 1.59), zp - 0.32, zp + 0.32))
        m = m.union(cyl_x(yh + s * 1.27, zp, xp - 21.0, xp - 18.0, 0.7))
    if tie:
        zt, o = z + ZB_TIE_Z + (ZB_TIE_W - 2.5) / 2, 1.15
        loop = box(x - o, x + ZB_W + o, yt - thick - o, DB - 0.05, zt, zt + 2.5).cut(box(x - 0.01, x + ZB_W + 0.01, yt - thick - 0.01, DB - o - 0.05, zt - 1, zt + 4))
        m = m.union(loop)
    return m


def make_driver_mock():
    """The driver board on the panel, with its connectors at their full height and the GPIO plug in place."""
    y = DRV_Y
    m = box(DRV_X1 - DRV_W, DRV_X1, y - 1.6, y, DRV_Z0, DRV_Z0 + DRV_H)
    m = m.union(box(DRV_X1 - DRV_W, DRV_X1 + 1.0, y - 0.01, y + 5.6, DRV_Z0, DRV_Z0 + DRV_H))
    return m.union(box(DRV_GPIO_X - 3.4, DRV_GPIO_X + 3.4, y, y + 3.2, DRV_Z0 - 6.0, DRV_Z0 + 0.1))


def make_panel_mock():
    return box(-PW / 2, PW / 2, LIP_T, LIP_T + PD, B + CLR, B + CLR + PH)


# ----------------------------------------------------------------------------
# Build + export
# ----------------------------------------------------------------------------
def build():
    return {
        "body": make_body(),
        "cover": make_cover(),
        "round_cap": make_round_cap(),
        "bar_cap": make_bar_cap(),
        "washer": make_washer(),
        "panel": make_panel_mock(),
    }


def place(parts):
    """Assembled positions (for STEP / renders)."""
    a = {"body": parts["body"], "cover": parts["cover"], "panel": parts["panel"]}
    a["cap_left"] = parts["round_cap"].translate((-RB_X, BTN_Y, H))
    a["cap_right"] = parts["round_cap"].translate((RB_X, BTN_Y, H))
    a["bar"] = parts["bar_cap"].translate((0, BTN_Y, H))
    return a


if __name__ == "__main__":
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "out")
    os.makedirs(out, exist_ok=True)
    p = build()

    # print orientations: body front-face down, cover outside-face down, caps top-face down
    body_p = p["body"].rotate((0, 0, 0), (1, 0, 0), 90).translate((0, H / 2, 0))
    cover_p = p["cover"].rotate((0, 0, 0), (1, 0, 0), -90).translate((0, -H / 2, D))
    rcap_p = p["round_cap"].rotate((0, 0, 0), (1, 0, 0), 180).translate((0, 0, 6.5))
    bar_p = p["bar_cap"].rotate((0, 0, 0), (1, 0, 0), 180).translate((0, 0, 5.0))
    tol, ang = 0.03, 0.15
    cq.exporters.export(body_p, f"{out}/body.stl", tolerance=tol, angularTolerance=ang)
    cq.exporters.export(cover_p, f"{out}/back_cover.stl", tolerance=tol, angularTolerance=ang)
    cq.exporters.export(rcap_p, f"{out}/round_button_x2.stl", tolerance=tol, angularTolerance=ang)
    cq.exporters.export(bar_p, f"{out}/bar_button.stl", tolerance=tol, angularTolerance=ang)

    asm = cq.Assembly(name="scoreboard")
    colors = {"body": (0.93, 0.92, 0.9), "cover": (0.93, 0.92, 0.9), "panel": (0.08, 0.08, 0.09),
              "cap_left": (0.95, 0.35, 0.2), "cap_right": (0.95, 0.35, 0.2), "bar": (0.15, 0.15, 0.16)}
    for name, shp in place(p).items():
        asm.add(shp, name=name, color=cq.Color(*colors[name]))
    asm.add(make_pcb_mock(), name="button_pcb", color=cq.Color(0.12, 0.42, 0.24))
    asm.add(make_switch_mocks(), name="switches", color=cq.Color(0.25, 0.25, 0.28))
    asm.add(socket_mock(), name="usb_socket", color=cq.Color(0.1, 0.1, 0.1))
    asm.add(make_zigbee_mock(), name="zigbee_board", color=cq.Color(0.1, 0.1, 0.1))
    asm.save(f"{out}/scoreboard_assembly.step")

    for k in ("body", "cover", "round_cap", "bar_cap"):
        print(f"{k:10s} volume {p[k].val().Volume() / 1000:7.1f} cm3")
    print(f"outer size {W:.1f} x {D:.1f} x {H:.1f} mm")
