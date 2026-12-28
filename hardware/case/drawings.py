"""Line drawings of the case, taken from the CAD model by hidden-line removal.
Writes drawings.json: for each view, the visible edges as polylines in millimetres.
The website draws them as hairlines (tools/build_site.py).   Run: python3 drawings.py"""
import json, math, sys
import cadquery as cq
from OCP.BRepAdaptor import BRepAdaptor_Curve
from OCP.BRepLib import BRepLib
from OCP.GCPnts import GCPnts_QuasiUniformDeflection
from OCP.HLRAlgo import HLRAlgo_Projector
from OCP.HLRBRep import HLRBRep_Algo, HLRBRep_HLRToShape
from OCP.TopAbs import TopAbs_EDGE
from OCP.TopExp import TopExp_Explorer
from OCP.TopoDS import TopoDS
from OCP.gp import gp_Ax2, gp_Dir, gp_Pnt
import scoreboard_case as sc


def polylines(compound, defl=0.08):
    out = []
    if compound is None or compound.IsNull():
        return out
    BRepLib.BuildCurves3d_s(compound)
    ex = TopExp_Explorer(compound, TopAbs_EDGE)
    while ex.More():
        c = BRepAdaptor_Curve(TopoDS.Edge_s(ex.Current()))
        d = GCPnts_QuasiUniformDeflection(c, defl)
        if d.IsDone() and d.NbPoints() >= 2:
            pts = [d.Value(i + 1) for i in range(d.NbPoints())]
            out.append([[round(p.X(), 2), round(p.Y(), 2)] for p in pts])
        ex.Next()
    return out


def view(shapes, normal, xdir):
    """shapes: {name: shape}. Returns {name: polylines}; each part is hidden by all the others."""
    algo = HLRBRep_Algo()
    names = list(shapes)
    for n in names:
        algo.Add(shapes[n].val().wrapped if hasattr(shapes[n], "val") else shapes[n])
    algo.Projector(HLRAlgo_Projector(gp_Ax2(gp_Pnt(0, 0, 0), gp_Dir(*normal), gp_Dir(*xdir))))
    algo.Update(); algo.Hide()
    h = HLRBRep_HLRToShape(algo)
    res = {}
    for n in names:
        s = shapes[n].val().wrapped if hasattr(shapes[n], "val") else shapes[n]
        res[n] = polylines(h.VCompound(s)) + polylines(h.OutLineVCompound(s))
    return res


def main():
    p = sc.build(); a = sc.place(p)
    case = {k: a[k] for k in ("body", "cover", "cap_left", "cap_right", "bar")}
    case["socket"] = sc.socket_mock()
    out = {"size": {"w": sc.W, "d": sc.D, "h": sc.H},
           "window": {"x0": -sc.PKW / 2 + sc.LIP_OV, "x1": sc.PKW / 2 - sc.LIP_OV, "z0": sc.B + sc.LIP_OV, "z1": sc.B + sc.PKH - sc.LIP_OV},
           "panel": {"x0": -128.0, "x1": 128.0, "z0": sc.B + sc.CLR, "z1": sc.B + sc.CLR + 128.0},
           "buttons": {"round_x": sc.RB_X, "round_r": sc.RB_R, "bar_l": sc.BAR_L, "bar_w": sc.BAR_W, "y": sc.BTN_Y},
           "views": {}}
    views = {"front": ((0, -1, 0), (1, 0, 0)), "top": ((0, 0, 1), (1, 0, 0)),
             "back": ((0, 1, 0), (-1, 0, 0)), "side": ((1, 0, 0), (0, 1, 0))}
    for name, (n, x) in views.items():
        out["views"][name] = view(case, n, x); print(name, sum(len(v) for v in out["views"][name].values()), "edges", flush=True)
    # the cover turned over: groove up
    up = dict(case); up["cover"] = sc.flip(case["cover"]); up["socket"] = sc.flip(case["socket"])
    out["views"]["back_up"] = view(up, (0, 1, 0), (-1, 0, 0)); print("back_up", flush=True)

    # exploded view from the front, right and above, pulled apart front to back
    ex = {"body": a["body"], "panel": sc.make_panel_mock().translate((0, 70, 0)),
          "pcb": sc.make_pcb_mock().translate((0, 70, 34)), "cover": a["cover"].translate((0, 150, 0)),
          "cap_left": a["cap_left"].translate((0, 0, 30)), "cap_right": a["cap_right"].translate((0, 0, 30)),
          "bar": a["bar"].translate((0, 0, 30))}
    n = (1 / math.sqrt(3), -1 / math.sqrt(3), 1 / math.sqrt(3)); x = (1 / math.sqrt(2), 1 / math.sqrt(2), 0)
    out["views"]["exploded"] = view(ex, n, x); print("exploded", flush=True)
    out["iso"] = {"n": n, "x": x}
    json.dump(out, open("drawings.json", "w"), separators=(",", ":"))
    print("wrote drawings.json")


if __name__ == "__main__":
    main()
