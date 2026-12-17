#!/usr/bin/env python3
"""Generate a reproducible beveled M-1 chassis blockout OBJ (millimetres)."""
from pathlib import Path
from itertools import product
import math

OUT = Path(__file__).resolve().parents[2] / "Assets" / "Models" / "chassis"
OUT.mkdir(parents=True, exist_ok=True)
vertices = []
objects = []

def add_mesh(name, material, points, polygons):
    start = len(vertices) + 1
    vertices.extend(points)
    objects.append((name, material, [[i + start for i in poly] for poly in polygons]))

def add_beveled_box(name, material, lo, hi, bevel):
    corners = list(product((0, 1), repeat=3))
    coords, pts = {}, []
    for c in corners:
        p = [lo[i] if c[i] == 0 else hi[i] for i in range(3)]
        for shifted in range(3):
            q = p.copy()
            q[shifted] += bevel if c[shifted] == 0 else -bevel
            coords[(c, shifted)] = len(pts)
            pts.append(q)
    polys = []
    for axis in range(3):
        other = [i for i in range(3) if i != axis]
        for side in (0, 1):
            ring = []
            for c in corners:
                if c[axis] == side:
                    ring.extend([coords[(c, other[0])], coords[(c, other[1])]])
            cx = sum(pts[i][other[0]] for i in ring) / len(ring)
            cy = sum(pts[i][other[1]] for i in ring) / len(ring)
            ring.sort(key=lambda i: math.atan2(pts[i][other[1]]-cy, pts[i][other[0]]-cx))
            polys.append(ring)
    for axis in range(3):
        other = [i for i in range(3) if i != axis]
        for s0, s1 in product((0, 1), repeat=2):
            c0 = [0, 0, 0]; c1 = [0, 0, 0]
            c0[other[0]] = c1[other[0]] = s0
            c0[other[1]] = c1[other[1]] = s1
            c0[axis] = 0; c1[axis] = 1
            c0, c1 = tuple(c0), tuple(c1)
            polys.append([coords[(c0, other[0])], coords[(c0, other[1])],
                          coords[(c1, other[1])], coords[(c1, other[0])]])
    for c in corners:
        polys.append([coords[(c, 0)], coords[(c, 1)], coords[(c, 2)]])
    add_mesh(name, material, pts, polys)

def add_cylinder(name, material, center, radius, depth, sides=16):
    x, y, z = center
    pts = [[x + radius*math.cos(2*math.pi*i/sides),
            y + radius*math.sin(2*math.pi*i/sides), zz]
           for zz in (z, z+depth) for i in range(sides)]
    polys = [list(range(sides-1, -1, -1)), list(range(sides, 2*sides))]
    for i in range(sides):
        j = (i+1) % sides
        polys.append([i, j, sides+j, sides+i])
    add_mesh(name, material, pts, polys)

add_beveled_box("MainSteelChassis", "Matte_Black_Steel", (-210,-145,0), (210,145,48), 3.0)
add_beveled_box("BrushedAluminiumTopPlate", "Brushed_Aluminium", (-207,-142,48), (207,142,52), 2.0)
add_beveled_box("LeftWalnutSideCheek", "Walnut", (-226,-145,0), (-210,145,58), 2.0)
add_beveled_box("RightWalnutSideCheek", "Walnut", (210,-145,0), (226,145,58), 2.0)
add_beveled_box("RearConnectorRail", "Dark_Steel", (-202,112,48), (202,145,57), 1.5)
add_beveled_box("BottomFootRail", "Rubber", (-190,-130,-5), (190,130,0), 1.5)
for label, x, y in [("FL",-193,-128),("FR",193,-128),("RL",-193,96),("RR",193,96)]:
    add_cylinder("TopPlateFastener_"+label, "Fastener_Steel", (x,y,52), 3.0, 1.5)

lines = ["# Hunterice Records M-1 chassis blockout",
         "# Procedural beveled polygon mesh; units are millimetres",
         "# Origin: centre of footprint at bottom plane; front is negative Y",
         "mtllib M1_chassis_blockout.mtl"]
lines += ["v " + " ".join(f"{v:.4f}" for v in p) for p in vertices]
lines.append("s off")
for name, material, polygons in objects:
    lines += ["o "+name, "usemtl "+material]
    lines += ["f "+" ".join(map(str, face)) for face in polygons]
(OUT / "M1_chassis_blockout.obj").write_text("\n".join(lines)+"\n", encoding="utf-8")
print(f"Generated {len(vertices)} vertices, {sum(len(o[2]) for o in objects)} polygons, {len(objects)} objects")
