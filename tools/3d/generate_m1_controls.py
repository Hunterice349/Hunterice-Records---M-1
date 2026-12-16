#!/usr/bin/env python3
"""Generate the M-1 rotary and push-button hardware source meshes (millimetres).

This is a source-asset sheet: each named control is separated and positioned
for inspection/export. Runtime placement and parameter binding are deliberately
not changed by this generator.
"""
from pathlib import Path
import math

OUT = Path(__file__).resolve().parents[2] / "Assets" / "Models" / "controls"
OUT.mkdir(parents=True, exist_ok=True)
vertices = []
objects = []

def add_mesh(name, material, points, faces):
    start = len(vertices) + 1
    vertices.extend(points)
    objects.append((name, material, [[i + start for i in face] for face in faces]))

def lathe(name, material, cx, cy, profile, sides=48, knurl=0.0, knurl_start=0, knurl_end=0):
    pts = []
    for ring_index, (z, radius) in enumerate(profile):
        for i in range(sides):
            angle = 2.0 * math.pi * i / sides
            r = radius
            if knurl and knurl_start <= z <= knurl_end:
                r += knurl * (0.5 + 0.5 * math.cos(angle * 32.0))
            pts.append([cx + r * math.cos(angle), cy + r * math.sin(angle), z])
    faces = [list(range(sides-1, -1, -1))]
    for ring in range(len(profile)-1):
        for i in range(sides):
            j = (i+1) % sides
            a = ring*sides+i
            b = ring*sides+j
            c = (ring+1)*sides+j
            d = (ring+1)*sides+i
            faces.append([a,b,c,d])
    faces.append(list(range((len(profile)-1)*sides, len(profile)*sides)))
    add_mesh(name, material, pts, faces)

def box(name, material, cx, cy, cz, sx, sy, sz):
    x0,x1=cx-sx/2,cx+sx/2
    y0,y1=cy-sy/2,cy+sy/2
    z0,z1=cz-sz/2,cz+sz/2
    pts=[[x0,y0,z0],[x1,y0,z0],[x1,y1,z0],[x0,y1,z0],
         [x0,y0,z1],[x1,y0,z1],[x1,y1,z1],[x0,y1,z1]]
    faces=[[0,3,2,1],[4,5,6,7],[0,1,5,4],[1,2,6,5],[2,3,7,6],[3,0,4,7]]
    add_mesh(name,material,pts,faces)

def ring(name, material, cx, cy, outer, inner, z0, z1, sides=48):
    pts=[]
    for z,r in ((z0,outer),(z0,inner),(z1,outer),(z1,inner)):
        for i in range(sides):
            a=2*math.pi*i/sides
            pts.append([cx+r*math.cos(a),cy+r*math.sin(a),z])
    faces=[]
    for i in range(sides):
        j=(i+1)%sides
        faces.extend([[i,j,2*sides+j,2*sides+i],
                      [sides+i,3*sides+i,3*sides+j,sides+j],
                      [2*sides+i,2*sides+j,3*sides+j,3*sides+i],
                      [i,sides+i,sides+j,j]])
    add_mesh(name,material,pts,faces)

# Six machined rotary controls, all with a matching grip and pointer.
knobs=[
    ("Color",0.0,"Anodized_Black"),
    ("Scratch",42.0,"Anodized_Black"),
    ("MixA",84.0,"Anodized_Black"),
    ("PanA",126.0,"Anodized_Black"),
    ("MixB",168.0,"Anodized_Black"),
    ("PanB",210.0,"Anodized_Black"),
]
profile=[(0.0,10.2),(0.7,11.4),(1.6,12.0),(2.4,12.0),
         (3.0,11.7),(10.8,11.7),(11.8,10.9),(12.4,9.8),
         (12.6,8.8)]
for name,x,material in knobs:
    lathe("Rotary_"+name+"_Body",material,x,0.0,profile,48,0.48,3.0,10.8)
    ring("Rotary_"+name+"_Lower_Rim","Machined_Aluminium",x,0.0,12.1,11.35,1.3,1.8)
    lathe("Rotary_"+name+"_Top_Inset","Top_Cap_Black",x,0.0,
          [(12.55,8.8),(12.75,8.2),(12.8,0.0)],48)
    # Raised pointer insert on the cap, aligned to the zero position.
    box("Rotary_"+name+"_Pointer","Indicator_White",x,5.3,12.94,1.35,4.1,0.28)
    # Small centre medallion adds a machined focal point.
    lathe("Rotary_"+name+"_Hub","Machined_Aluminium",x,0.0,
          [(12.78,1.65),(13.0,1.45),(13.05,0.0)],32)

# Nine push-button assemblies: two D, two MK, four BPM arrows and one DU.
buttons=[
    ("D_A",-4.0),("D_B",16.0),
    ("MK_A",36.0),("MK_B",56.0),
    ("BPM_Down_A",76.0),("BPM_Up_A",96.0),
    ("BPM_Down_B",116.0),("BPM_Up_B",136.0),
    ("DU",164.0),
]
for name,x in buttons:
    radius=8.5 if name!="DU" else 12.0
    height=5.0 if name!="DU" else 6.0
    lathe("PushButton_"+name+"_Plunger","Button_Black",x,-42.0,
          [(0.0,radius-1.0),(0.6,radius),(height-0.8,radius),
           (height,radius-0.8)],40)
    ring("PushButton_"+name+"_Bezel","Machined_Aluminium",x,-42.0,
         radius+1.1,radius-0.25,-0.2,0.65,40)
    lathe("PushButton_"+name+"_Cap","Button_Cap",x,-42.0,
          [(height-0.05,radius-1.0),(height+0.15,radius-1.3),
           (height+0.2,0.0)],40)
    if name.startswith("BPM_"):
        # Directional tactile ridge; arrow artwork remains the UI label.
        direction=1.0 if "_Up_" in name else -1.0
        box("PushButton_"+name+"_Tactile_Ridge","Indicator_White",
            x,-42.0+direction*2.0,height+0.35,1.0,3.0,0.22)
    else:
        lathe("PushButton_"+name+"_Indicator","Indicator_White",x,-42.0,
              [(height+0.18,1.15),(height+0.3,0.0)],24)

lines=[
    "# Hunterice Records M-1 rotary and push-button source meshes",
    "# Units: millimetres. Source asset sheet, not final panel placement.",
    "mtllib M1_controls.mtl",
]
lines += ["v "+" ".join(f"{v:.5f}" for v in point) for point in vertices]
lines.append("s off")
for name,material,faces in objects:
    lines += ["o "+name,"usemtl "+material]
    lines += ["f "+" ".join(map(str,face)) for face in faces]
(OUT/"M1_controls.obj").write_text("\n".join(lines)+"\n",encoding="utf-8")
(OUT/"M1_controls.mtl").write_text("""newmtl Anodized_Black
Ka 0.018 0.020 0.024
Kd 0.055 0.062 0.072
Ks 0.38 0.40 0.44
Ns 145

newmtl Top_Cap_Black
Ka 0.025 0.027 0.030
Kd 0.075 0.080 0.086
Ks 0.28 0.30 0.33
Ns 110

newmtl Machined_Aluminium
Ka 0.10 0.11 0.12
Kd 0.34 0.37 0.40
Ks 0.72 0.74 0.77
Ns 190

newmtl Indicator_White
Ka 0.55 0.56 0.57
Kd 0.88 0.90 0.92
Ks 0.20 0.20 0.20
Ns 70

newmtl Button_Black
Ka 0.015 0.017 0.020
Kd 0.040 0.046 0.052
Ks 0.30 0.32 0.35
Ns 120

newmtl Button_Cap
Ka 0.025 0.028 0.032
Kd 0.085 0.095 0.105
Ks 0.34 0.36 0.39
Ns 135
""",encoding="utf-8")
print(f"Generated {len(vertices)} vertices, {sum(len(o[2]) for o in objects)} faces, {len(objects)} named control parts")
