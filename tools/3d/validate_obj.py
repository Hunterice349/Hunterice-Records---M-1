#!/usr/bin/env python3
"""Dependency-free structural validation for the M-1 OBJ source meshes."""
from pathlib import Path
import sys

def validate(path: Path) -> None:
    vertices = []
    faces = 0
    objects = set()
    materials = set()
    used_materials = set()
    mtllibs = []
    for line_no, raw in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        fields = line.split()
        tag, values = fields[0], fields[1:]
        if tag == "v":
            if len(values) != 3:
                raise ValueError(f"{path}:{line_no}: vertex must have 3 coordinates")
            vertices.append(tuple(float(v) for v in values))
        elif tag == "f":
            if len(values) < 3:
                raise ValueError(f"{path}:{line_no}: face has fewer than 3 vertices")
            for token in values:
                index = int(token.split("/")[0])
                if index == 0 or abs(index) > len(vertices):
                    raise ValueError(f"{path}:{line_no}: invalid vertex index {index}")
            faces += 1
        elif tag == "o":
            objects.add(" ".join(values))
        elif tag == "mtllib":
            mtllibs.extend(values)
        elif tag == "usemtl":
            used_materials.add(" ".join(values))
    if len(vertices) < 8 or faces < 6 or not objects:
        raise ValueError(f"{path}: mesh is empty or incomplete")
    if not mtllibs:
        raise ValueError(f"{path}: no material library declared")
    for lib in mtllibs:
        if not (path.parent / lib).is_file():
            raise ValueError(f"{path}: missing material library {lib}")
    declared = set()
    for lib in mtllibs:
        for raw in (path.parent / lib).read_text(encoding="utf-8").splitlines():
            if raw.strip().startswith("newmtl "):
                declared.add(raw.strip()[7:])
    missing = used_materials - declared
    if missing:
        raise ValueError(f"{path}: undefined materials: {sorted(missing)}")
    mins = [min(v[i] for v in vertices) for i in range(3)]
    maxs = [max(v[i] for v in vertices) for i in range(3)]
    if any(maxs[i] <= mins[i] for i in range(3)):
        raise ValueError(f"{path}: degenerate bounds")
    print(f"PASS {path}: {len(vertices)} vertices, {faces} faces, {len(objects)} objects, bounds {mins}..{maxs}")

if __name__ == "__main__":
    targets = [Path(p) for p in sys.argv[1:]]
    if not targets:
        targets = sorted(Path("Assets/Models").rglob("*.obj"))
    if not targets:
        raise SystemExit("No OBJ source meshes found")
    for target in targets:
        validate(target)
