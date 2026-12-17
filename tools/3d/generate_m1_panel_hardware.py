#!/usr/bin/env python3
"""Generate M-1 raised panel hardware as a lightweight OBJ assembly (mm).

Coordinates are derived from the current 1200x800 editor layout and the
414x284 mm usable aluminium panel. This creates raised mounting collars and
display bezels, not boolean cut-outs in the chassis plate.
"""
from pathlib import Path
import math

OUT = Path(__file__).resolve().parents[2] / "Assets" / "Models" / "panel"
OUT.mkdir(parents=True, exist_ok=True)
vertices = []
objects = []

def add_mesh(name, material, points, faces):
    start = len(vertices) + 1
    vertices.extend(points)
    objects.append((name, material, [[i + start for i in f] for f in faces]))

def add_box(name, material, cx, cy, width, depth, z0, z1, bevel=0.0):
    x0, x1 = cx-width/2, cx+width/2
    y0, y1 = cy-depth/2, cy+depth/2
    b = min(bevel, width*0.2, depth*0.2, (z1-z0)*0.45)
    pts = [
        [x0+b,y0+b,z0],[x1-b,y0+b,z0],[x1-b,y1-b,z0],[x0+b,y1-b,z0],
        [x0,y0,z0+b],[x1,y0,z0+b],[x1,y1,z0+b],[x0,y1,z0+b],
        [x0+b,y0+b,z1],[x1-b,y0+b,z1],[x1-b,y1-b,z1],[x0+b,y1-b,z1],
        [x0,y0,z1-b],[x1,y0,z1-b],[x1,y1,z1-b],[x0,y1,z1-b],
    ]
    faces = [
        [0,3,2,1],[8,9,10,11],
        [0,1,5,4],[1,2,6,5],[2,3,7,6],[3,0,4,7],
        [4,5,13,12],[5,6,14,13],[6,7,15,14],[7,4,12,15],
        [12,13,9,8],[13,14,10,9],[14,15,11,10],[15,12,8,11],
    ]
    add_mesh(name, material, pts, faces)

def add_ring(name, cx, cy, outer, inner, z0, z1, sides=32):
    pts = []
    for z, radius in ((z0,outer),(z0,inner),(z1,outer),(z1,inner)):
        for i in range(sides):
            a = 2*math.pi*i/sides
            pts.append([cx+radius*math.cos(a),cy+radius*math.sin(a),z])
    faces = []
    for i in range(sides):
        j = (i+1) % sides
        faces.extend([
            [i,j,2*sides+j,2*sides+i],
            [sides+i,3*sides+i,3*sides+j,sides+j],
            [2*sides+i,2*sides+j,3*sides+j,3*sides+i],
            [i,sides+i,sides+j,j],
        ])
    add_mesh(name, "Panel_Hardware_Black", pts, faces)

def xy(px, py):
    return ((px-600.0)*0.345, (400.0-py)*0.355)

# Six machined rotary mounting collars.
dials = [("Color",437,146),("Scratch",933,146),("MixA",236,658),
         ("PanA",440,658),("MixB",885,658),("PanB",1091,658)]
for name, px, py in dials:
    x,y = xy(px,py)
    add_ring("DialMount_"+name,x,y,15.2,10.6,52.0,55.0)

def add_frame(name, cx, cy, width, height, rail, z0, z1, material):
    # Four independent rails leave the screen aperture genuinely open.
    add_box(name+"_Top",material,cx,cy+height/2-rail/2,width,rail,z0,z1,0.8)
    add_box(name+"_Bottom",material,cx,cy-height/2+rail/2,width,rail,z0,z1,0.8)
    add_box(name+"_Left",material,cx-width/2+rail/2,cy,rail,height-2*rail,z0,z1,0.6)
    add_box(name+"_Right",material,cx+width/2-rail/2,cy,rail,height-2*rail,z0,z1,0.6)

# Recessed-style raised frames around the two waveform displays.
for name, px, py, w, h in [
    ("WaveA",190+465/2,286+171/2,465,171),
    ("WaveB",720+465/2,286+171/2,465,171)]:
    x,y = xy(px,py)
    add_frame(name+"_OuterBezel",x,y,w*0.345,h*0.355,3.2,52.0,55.0,"Display_Bezel_Steel")
    add_frame(name+"_InnerLip",x,y,w*0.345-7.0,h*0.355-7.0,1.0,52.0,53.0,"Panel_Hardware_Black")

# BPM readout surrounds.
for name, px, py in [("BpmA",267+38,530+26),("BpmB",924+38,530+26)]:
    x,y = xy(px,py)
    add_frame(name+"_Bezel",x,y,76*0.345,52*0.355,2.0,52.0,54.5,"Display_Bezel_Steel")

# Low-profile mounting plates under deck buttons, arrows and Match-Key controls.
buttons = [
    ("DeckD_A",221,557,72,64),("BpmDown_A",371,557,42,58),
    ("BpmUp_A",419,557,42,58),("MatchKey_A",483,557,70,64),
    ("DeckD_B",878,557,72,64),("BpmDown_B",1028,557,42,58),
    ("BpmUp_B",1076,557,42,58),("MatchKey_B",1140,557,70,64),
    ("DU",673,597,142,142),
]
for name, px, py, w, h in buttons:
    x,y = xy(px,py)
    add_box("ButtonBase_"+name,"Panel_Hardware_Black",x,y,
            w*0.345,h*0.355,52.0,54.0,1.4)

lines = [
    "# Hunterice Records M-1 raised panel hardware",
    "# Units: millimetres; coordinates mapped from the 1200x800 editor",
    "# These are add-on collars/bezels, not boolean chassis cut-outs.",
    "mtllib M1_panel_hardware.mtl",
]
lines += ["v "+" ".join(f"{v:.4f}" for v in p) for p in vertices]
lines.append("s off")
for name, material, faces in objects:
    lines += ["o "+name,"usemtl "+material]
    lines += ["f "+" ".join(map(str,f)) for f in faces]
(OUT/"M1_panel_hardware.obj").write_text("\n".join(lines)+"\n",encoding="utf-8")
(OUT/"M1_panel_hardware.mtl").write_text("""newmtl Panel_Hardware_Black
Ka 0.018 0.020 0.023
Kd 0.055 0.062 0.070
Ks 0.32 0.34 0.37
Ns 115

newmtl Display_Bezel_Steel
Ka 0.07 0.075 0.08
Kd 0.22 0.25 0.28
Ks 0.58 0.60 0.63
Ns 150
""",encoding="utf-8")
print(f"Generated {len(vertices)} vertices, {sum(len(o[2]) for o in objects)} faces, {len(objects)} panel components")
