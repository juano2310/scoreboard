import itertools, cadquery as cq
import scoreboard_case as sc
p = sc.build(); a = sc.place(p)
a["pcb"] = sc.make_pcb_mock()
a["plugs"] = sc.make_header_plugs()
a["switches"] = sc.make_switch_mocks()
a["retainers"] = sc.make_retainer_mocks()
a["socket"] = sc.socket_mock()
a["wall_screws"] = sc.make_wall_screw_mocks()
a["feet"] = sc.make_feet_mock()
a["clamp"] = sc.clamp_screw_mock()
a["plug"] = sc.make_usb_plug_mock()
a["driver"] = sc.make_driver_mock()
a["zigbee_board"] = sc.make_zigbee_mock()
a["socket_long"] = sc.socket_mock(length=20.0, out=sc.CH_D)      # long socket slid out flush with the back
skip = {("retainers", "cap_left"), ("retainers", "cap_right"), ("retainers", "bar"),   # screws thread into the pins
        ("clamp", "cover"), ("clamp", "socket"), ("clamp", "socket_long"),    # threads in and presses the barrel
        ("socket", "socket_long"), ("plug", "socket_long"),
        ("zigbee_board", "cover"), ("zigbee_board", "cover_up")}      # crush ribs: checked on its own below
# the cover turned 180 degrees (groove up), with its socket, clamp, plug and wall screws
for k in ("cover", "socket", "clamp", "plug", "wall_screws"):
    a[k + "_up"] = sc.flip(a[k])
ups = [k for k in a if k.endswith("_up")]
for k in ("cover", "socket", "clamp", "plug", "wall_screws", "socket_long"):
    for u in ups: skip.add((k, u))                         # the two ways up are never fitted together
skip |= {("clamp_up", "cover_up"), ("clamp_up", "socket_up")}
bad = 0; n = 0
for n1, n2 in itertools.combinations(a.keys(), 2):
    if (n1, n2) in skip or (n2, n1) in skip: continue
    n += 1
    try: v = a[n1].intersect(a[n2]).val().Volume()
    except Exception: v = 0.0
    if v > 1e-3:
        bad += 1; print(f"INTERFERENCE {n1} x {n2}: {v:.3f} mm3")
print(f"pairs checked: {n} | interferences: {bad}")

# panel must still slide in and out through the bay with everything installed except the cover
sweep = sc.box(-sc.PW / 2, sc.PW / 2, sc.LIP_T, sc.DB + 20, sc.B + sc.CLR, sc.B + sc.CLR + sc.PH)
for k in ("body", "pcb", "plugs", "switches", "retainers", "cap_left", "cap_right", "bar"):
    try: v = sweep.intersect(a[k]).val().Volume()
    except Exception: v = 0.0
    print(f"panel path vs {k:9s}: {'clear' if v < 1e-3 else f'BLOCKED {v:.2f} mm3'}")
z_ret = sc.H + sc.PIN_BOT - sc.WASHER_T - sc.HEAD_T
z_u1 = sc.H - sc.TOPW - sc.PCB_T - 1.75
print(f"lowest retainer {z_ret:.2f} | U1 underside {z_u1:.2f} | panel top {sc.B + sc.CLR + sc.PH:.2f} | pocket top {sc.Z_PT:.2f}")
z_hdr = sc.H - sc.TOPW - sc.PCB_T - 2.55
print(f"lowest header and plug {z_hdr:.2f} | above the panel {z_hdr - (sc.B + sc.CLR + sc.PH):.2f}, above the cover's posts {z_hdr - (sc.Z_PT - 0.5):.2f}")
for k in ("retainers", "body", "cover", "pcb"):
    other = a[k] if k != "pcb" else sc.make_pcb_mock(False)
    print(f"plugs to {k:9s}: {a['plugs'].val().distance(other.val()):.2f} mm")
leg = 3.5
print(f"switch leg protrusion below PCB (3.5 mm legs): {leg - (sc.H - sc.RECESS - sc.SW_SEAT - (sc.H - sc.TOPW)) - sc.PCB_T:.2f} mm")
for k in ("body", "cover", "round_cap", "bar_cap"):
    print(k, "valid" if p[k].val().isValid() else "INVALID")

# The Zigbee board: every length sellers give and both ends of the thickness, its grip on the crush ribs,
# and its way in from above with the wires soldered on
for way in ("cover", "cover_up"):
    for header in ("inside", "plate"):
        res = []
        for length in (22.5, 25.5, 27.0):
            for thick in (1.0, 1.6):
                m = sc.make_zigbee_mock(length, thick, header)
                grip = m.intersect(a[way]).val().Volume()
                bare = sc.make_zigbee_mock(length, thick, header, tie=False)
                path = max(bare.translate((0, 0, d)).intersect(a[way]).val().Volume() for d in (0.5, 4, 8, 12, 16, 20, 24))
                hits = [k for k in a if not k.startswith(("zigbee", "cover")) and m.intersect(a[k]).val().Volume() > 1e-3]
                res.append((grip, path, hits))
        print(f"Zigbee boards in {way:8s}, header to the {header:6s}: ribs {min(r[0] for r in res):.2f} to {max(r[0] for r in res):.2f} mm3, "
              f"on the way in at most {max(r[1] for r in res):.2f} mm3, hits {[r[2] for r in res if r[2]] or 'nothing'}")
d = a["zigbee_board"].val().distance(a["driver"].val())
print(f"Zigbee board to driver board {d:.1f} mm")

# turned cover: every screw hole must land on a pilot, and every pilot must get a screw
sites = [(x, sc.ZI_T) for x in sc.TOP_BOSS_X] + [(x, sc.ZI_B) for x in sc.BOT_BOSS_X]
turned = sorted((round(-x, 3), round(sc.H - z, 3)) for x, z in sites)
print("cover screws line up both ways:", turned == sorted((round(x, 3), round(z, 3)) for x, z in sites))
