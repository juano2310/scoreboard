"""Meshes of the case for the 3D view on the web site (site/models/*.stl), in assembly position
and coarser than the print files.   Run: python3 web_meshes.py"""
import os
import cadquery as cq
import scoreboard_case as sc

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "site", "models")
os.makedirs(out, exist_ok=True)
p = sc.build()
parts = {"body": p["body"], "cover": p["cover"], "round_cap": p["round_cap"], "bar_cap": p["bar_cap"]}
for name, shape in parts.items():
    f = os.path.join(out, name + ".stl")
    coarse = name == "cover"        # 200 grille dimples: keep the file small
    cq.exporters.export(shape, f, tolerance=0.3 if coarse else 0.12, angularTolerance=0.6 if coarse else 0.28)
    print(name, os.path.getsize(f) // 1024, "KB")
