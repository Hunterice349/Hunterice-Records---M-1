# M-1 3D model assets

This directory contains source meshes for the M-1 enclosure and controls.
A source mesh is not considered runtime-integrated until its geometry, dimensions,
materials, reference renders, optimized atlas and fallback have been reviewed.

## Accepted source formats
- Preferred interchange: glTF 2.0 binary (`.glb`) or glTF (`.gltf` with local textures).
- Optional authoring source: Blender `.blend`.
- FBX/OBJ may be retained as source, but must be converted and validated before runtime use.

## Required asset groups
- `chassis/`: front plate, wood side cheeks, side depth and rear shell.
- `knobs/`: Color, Scratch, Mix A/B, Pan A/B.
- `buttons/`: D, MK, BPM arrows and DU.
- `displays/`: BPM bezels and waveform glass/bezel assemblies.

## First chassis source
`chassis/M1_chassis_blockout.obj` is a procedural, low-detail assembly blockout:
- overall envelope: 452 × 290 × 63 mm (including feet);
- origin: centre of enclosure footprint at the bottom plane;
- front: negative Y; vertical axis: Z;
- separate named objects for steel shell, front plate, walnut cheeks, rear rail and feet;
- material definitions are local in `M1_chassis_blockout.mtl`.

This is a genuine polygon mesh source, not a finished production model. It is intentionally
a dimensional first pass; bevels, fasteners, accurate connector cut-outs, panel recesses,
and visual approval remain outstanding. Geometry was authored specifically for this project;
no third-party model is redistributed.

## Integration policy
The JUCE editor remains the production fallback. First rollout should use offline-rendered,
transparent sprite sequences/atlases from approved meshes, not mandatory real-time GPU rendering.
Keep current 2D artwork as fallback. Do not embed raw high-resolution authoring textures in VST3.
