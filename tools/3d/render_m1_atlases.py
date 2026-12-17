#!/usr/bin/env python3
"""Render M-1 OBJ control meshes to deterministic transparent sprite atlases.

Uses Pillow only (already installed by the CI asset-preparation step). The
renderer is an offline build tool; the VST never creates a GPU context.
"""
from pathlib import Path
import math
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[2]
OBJ = ROOT / "Assets/Models/controls/M1_controls.obj"
OUT = ROOT / "Assets/Rendered3D"
SIZE = 96
KNOB_NAMES = ("Color", "Scratch", "MixA", "PanA", "MixB", "PanB")
BUTTON_NAMES = ("D_A", "D_B", "MK_A", "MK_B", "BPM_Down_A",
                "BPM_Up_A", "BPM_Down_B", "BPM_Up_B", "DU")
MATERIALS = {
    "Anodized_Black": (25, 31, 39), "Top_Cap_Black": (39, 46, 54),
    "Machined_Aluminium": (164, 178, 190), "Indicator_White": (220, 235, 244),
    "Button_Black": (26, 33, 41), "Button_Cap": (63, 76, 88),
}
LIGHT = (-0.42, -0.55, 0.72)
CAMERA = (0.8660254, 0.5, 0.0, -0.25, 0.4330127, 0.82, -0.45, 0.7, 0.28)

def parse_obj(path):
    vertices, objects = [], []
    name, material, faces = "", "Anodized_Black", []
    for raw in path.read_text(encoding="utf-8").splitlines():
        p = raw.strip().split()
        if not p or p[0].startswith("#"):
            continue
        if p[0] == "v":
            vertices.append(tuple(map(float, p[1:4])))
        elif p[0] == "o":
            if name:
                objects.append((name, material, faces))
            name, faces = " ".join(p[1:]), []
        elif p[0] == "usemtl":
            material = " ".join(p[1:])
        elif p[0] == "f":
            ids = [int(x.split("/")[0]) for x in p[1:]]
            ids = [i-1 if i > 0 else len(vertices)+i for i in ids]
            for i in range(1, len(ids)-1):
                faces.append((ids[0], ids[i], ids[i+1], material))
    if name:
        objects.append((name, material, faces))
    if not vertices or not objects:
        raise ValueError(f"Empty OBJ source: {path}")
    return vertices, objects

def unit(v):
    n = math.sqrt(sum(x*x for x in v))
    return tuple(x/n for x in v) if n > 1e-12 else (0.0, 0.0, 1.0)

def project(v):
    x, y, z = v
    sx = CAMERA[0]*x + CAMERA[1]*y
    sy = CAMERA[3]*x + CAMERA[4]*y + CAMERA[5]*z
    depth = CAMERA[6]*x + CAMERA[7]*y + CAMERA[8]*z
    return sx, sy, depth

def render(objects, vertices, prefix, angle=0.0, pressed=False):
    selected = [(n, m, f) for n, m, f in objects if n.startswith(prefix)]
    if not selected:
        raise ValueError(f"No OBJ objects match {prefix}")
    pivot_x = sum(vertices[i][0] for _,_,faces in selected for face in faces for i in face[:3]) / max(
        1, sum(3 for _,_,faces in selected for _ in faces))
    pivot_y = sum(vertices[i][1] for _,_,faces in selected for face in faces for i in face[:3]) / max(
        1, sum(3 for _,_,faces in selected for _ in faces))
    zmin = min(vertices[i][2] for _,_,faces in selected for face in faces for i in face[:3])
    ca, sa = math.cos(angle), math.sin(angle)
    triangles = []
    projected = []
    for name, default_mat, faces in selected:
        move_plunger = pressed and any(k in name for k in ("Plunger", "_Cap", "Indicator", "Tactile_Ridge"))
        for ia, ib, ic, mat in faces:
            tri = []
            for idx in (ia, ib, ic):
                x, y, z = vertices[idx]
                x -= pivot_x; y -= pivot_y
                rx, ry = x*ca-y*sa, x*sa+y*ca
                rz = z-zmin-(1.4 if move_plunger else 0.0)
                tri.append((rx, ry, rz))
            p = [project(v) for v in tri]
            normal = unit(((tri[1][1]-tri[0][1])*(tri[2][2]-tri[0][2])-(tri[1][2]-tri[0][2])*(tri[2][1]-tri[0][1]),
                           (tri[1][2]-tri[0][2])*(tri[2][0]-tri[0][0])-(tri[1][0]-tri[0][0])*(tri[2][2]-tri[0][2]),
                           (tri[1][0]-tri[0][0])*(tri[2][1]-tri[0][1])-(tri[1][1]-tri[0][1])*(tri[2][0]-tri[0][0])))
            lambert = max(0.18, abs(sum(normal[i]*LIGHT[i] for i in range(3))))
            base = MATERIALS.get(mat, (90, 100, 110))
            shade = 0.48 + 0.62*lambert
            color = tuple(max(0, min(255, int(c*shade))) for c in base) + (255,)
            triangles.append((sum(q[2] for q in p)/3.0, [(q[0], q[1]) for q in p], color))
            projected.extend(p)
    if not projected:
        raise ValueError(f"No faces in OBJ group {prefix}")
    minx, maxx = min(p[0] for p in projected), max(p[0] for p in projected)
    miny, maxy = min(p[1] for p in projected), max(p[1] for p in projected)
    spanx, spany = max(maxx-minx, 1e-4), max(maxy-miny, 1e-4)
    scale = min((SIZE-12)/spanx, (SIZE-12)/spany)
    ox = (SIZE-spanx*scale)/2-minx*scale
    oy = (SIZE-spany*scale)/2+maxy*scale
    im = Image.new("RGBA", (SIZE, SIZE), (0,0,0,0))
    draw = ImageDraw.Draw(im, "RGBA")
    for _, pts, color in sorted(triangles, key=lambda t:t[0]):
        poly = [(ox+x*scale, oy-y*scale) for x,y in pts]
        draw.polygon(poly, fill=color)
    return im

def main():
    vertices, objects = parse_obj(OBJ)
    OUT.mkdir(parents=True, exist_ok=True)
    # 6 controls x 24 angle frames, packed as 4 columns by 6 rows per control.
    knobs = Image.new("RGBA", (4*SIZE, 6*6*SIZE), (0,0,0,0))
    for k, name in enumerate(KNOB_NAMES):
        for frame in range(24):
            tile = render(objects, vertices, "Rotary_"+name+"_", 2*math.pi*frame/24)
            knobs.alpha_composite(tile, ((frame%4)*SIZE, (k*6+frame//4)*SIZE))
    knob_path = OUT / "M1_knobs_atlas.png"
    knobs.save(knob_path, optimize=True)
    # 9 button assemblies x released/pressed states, 9 columns by 2 rows.
    buttons = Image.new("RGBA", (9*SIZE, 2*SIZE), (0,0,0,0))
    for i, name in enumerate(BUTTON_NAMES):
        buttons.alpha_composite(render(objects, vertices, "PushButton_"+name+"_"), (i*SIZE, 0))
        buttons.alpha_composite(render(objects, vertices, "PushButton_"+name+"_", pressed=True), (i*SIZE, SIZE))
    button_path = OUT / "M1_buttons_atlas.png"
    buttons.save(button_path, optimize=True)
    for path, expected in ((knob_path,(4*SIZE,36*SIZE)),(button_path,(9*SIZE,2*SIZE))):
        with Image.open(path) as check:
            if check.size != expected or check.mode != "RGBA":
                raise ValueError(f"Invalid atlas {path}: {check.size} {check.mode}")
            if check.getbbox() is None:
                raise ValueError(f"Transparent/empty atlas: {path}")
        print(f"PASS {path.relative_to(ROOT)}: {expected[0]}x{expected[1]} RGBA, {path.stat().st_size} bytes")
if __name__ == "__main__":
    main()
