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

# wall keyhole with its pocket, cut from the real cover, plate face down
piece = cov.intersect(sc.box(sc.KEY_X[1] - 12, sc.KEY_X[1] + 12, sc.DB - 10, sc.D + 1,
                             sc.KEY_Z - 12, sc.KEY_Z + sc.KEY_TRAVEL + 12))
piece = piece.rotate((0, 0, 0), (1, 0, 0), -90).translate((0, -sc.KEY_Z, sc.D))
cq.exporters.export(piece, "out/fit_test_keyhole.stl", tolerance=0.03, angularTolerance=0.15)

# Side ribs and both foot holes on one side, cut from the real body, front face down like the body prints
b = sc.make_body()
piece = b.intersect(sc.box(sc.FOOT_X[1] - 10, sc.W / 2 + 1, -1, sc.DB + 1, -1, 18))
piece = piece.rotate((0, 0, 0), (1, 0, 0), 90)
bb = piece.val().BoundingBox()
piece = piece.translate((-(bb.xmin + bb.xmax) / 2, -(bb.ymin + bb.ymax) / 2, -bb.zmin))
cq.exporters.export(piece, "out/fit_test_ribs_and_feet.stl", tolerance=0.03, angularTolerance=0.15)
print("exported fit_test_ribs_and_feet.stl")
