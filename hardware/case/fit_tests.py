import cadquery as cq
import scoreboard_case as sc
b = sc.make_body()
H = sc.H
corner = b.intersect(sc.box(80, 140, -1, 50, H - 32, H + 1))
corner = corner.rotate((0, 0, 0), (1, 0, 0), 90).translate((-106, H - 16, 0))
tripod = b.intersect(sc.box(-16, 16, -1, 50, -1, 14))
tripod = tripod.rotate((0, 0, 0), (1, 0, 0), 90).translate((0, 7, 0))
cq.exporters.export(corner, "out/fit_test_button_corner.stl", tolerance=0.03, angularTolerance=0.15)
cq.exporters.export(tripod, "out/fit_test_tripod_insert.stl", tolerance=0.03, angularTolerance=0.15)

# USB-C groove, tunnel and holder, cut from the real back cover, plate face down like the cover prints
cov = sc.make_cover()
piece = cov.intersect(sc.box(-13, 13, sc.Y_CH - sc.CH_WALL - sc.SOCK_LEN - 1, sc.D + 1, 0, sc.CH_TOP + 5))
piece = piece.rotate((0, 0, 0), (1, 0, 0), -90).translate((0, -(sc.CH_TOP + 5) / 2, sc.D))
cq.exporters.export(piece, "out/fit_test_usb_socket.stl", tolerance=0.03, angularTolerance=0.15)

# pocket of the ESP32-C6 with its cable tie bar, plate face down
x, _, z = sc.zigbee_board_place()
piece = cov.intersect(sc.box(x - 15, sc.ZB_POST_X - 0.5, sc.DB - 9.5, sc.D + 1, sc.B + 4.6, z + sc.ZB_TALL_Z + 2))
piece = piece.rotate((0, 0, 0), (1, 0, 0), -90).translate((-x, -z - 10, sc.D))
cq.exporters.export(piece, "out/fit_test_esp32_c6_pocket.stl", tolerance=0.03, angularTolerance=0.15)

# wall keyhole with its pocket, cut from the real cover, plate face down
piece = cov.intersect(sc.box(sc.KEY_X[1] - 12, sc.KEY_X[1] + 12, sc.DB - 10, sc.D + 1,
                             sc.KEY_Z - 12, sc.KEY_Z + sc.KEY_TRAVEL + 12))
piece = piece.rotate((0, 0, 0), (1, 0, 0), -90).translate((0, -sc.KEY_Z, sc.D))
cq.exporters.export(piece, "out/fit_test_keyhole.stl", tolerance=0.03, angularTolerance=0.15)

# Side ribs, and foot holes in four sizes marked underneath, in the real base thickness.
# Cut from the real body, front face down like the body prints, so the holes come out the same.
b = sc.make_body()
x0, x1, fx = sc.FOOT_X[1] - 10, sc.W / 2 + 1, sc.FOOT_X[1]
piece = b.intersect(sc.box(x0, x1, -1, sc.DB + 1, -1, 18))
for fy in sc.FOOT_Y:                                        # close the two holes of the body first
    piece = piece.union(sc.box(fx - 5, fx + 5, max(fy - 5, 2), min(fy + 6, 42.5), 0, sc.BOTW))
for i, d in enumerate((4.4, 4.6, 4.8, 5.0)):
    fy = 6.5 + 10.0 * i
    piece = piece.cut(sc.cyl_z(fx, fy, -1, sc.B + 1, d / 2))
    piece = piece.cut(sc.teardrop_z(fx, fy, sc.FOOT_BASE, sc.B + 1, sc.FOOT_POCKET / 2))
    mark = (cq.Workplane("XY").text(f"{d:.1f}", 5.0, 0.6, combine=False, halign="center", valign="center")
            .rotate((0, 0, 0), (0, 1, 0), 180).translate((fx + 12, fy, 0.5)))
    piece = piece.cut(mark)
piece = piece.rotate((0, 0, 0), (1, 0, 0), 90)
bb = piece.val().BoundingBox()
piece = piece.translate((-(bb.xmin + bb.xmax) / 2, -(bb.ymin + bb.ymax) / 2, -bb.zmin))
cq.exporters.export(piece, "out/fit_test_ribs_and_feet.stl", tolerance=0.03, angularTolerance=0.15)
print("exported fit_test_ribs_and_feet.stl")
