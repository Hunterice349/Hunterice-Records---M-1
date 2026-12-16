# M-1 3D asset integration plan

## Current verified baseline
The editor uses JUCE's 2D paint path, the supplied front chassis image, and layered 2.5D treatment. Windows and Ubuntu VST3 builds and the supplied-artwork audit pass at commit `87c5e85`. There are currently no checked-in mesh assets (`.glb`, `.gltf`, `.fbx`, `.obj`, or `.blend`) in the project asset tree.

## Rendering strategy
Use a staged, low-risk hybrid:
1. Author and approve source meshes outside the runtime plugin.
2. Render meshes offline into transparent angle/lighting sprite atlases.
3. Load optimized atlases through the existing JUCE BinaryData pipeline.
4. Keep current 2D artwork as a fallback for missing/corrupt atlases.
5. Consider real-time 3D only after a separate prototype proves stable in FL Studio and other target hosts.

This avoids introducing a graphics context or GPU dependency into the production editor before there is a tested need.

## Model order
1. Chassis assembly: front metal plate, left/right wooden cheeks, side depth and rear shell.
2. Six rotary controls: consistent scale, pivot, material family and 360-degree rotation renders.
3. D/MK/arrow/DU buttons: raised body, cap, pressed and released states.
4. BPM and waveform display assemblies: bezel, glass and reflection layers.

## Technical constraints
- Preserve the current editor aspect ratio and responsive layout.
- Preserve all 19 primary panel elements and their bounds/hit targets.
- Preserve parameter attachments, waveform interactions and all audio/DSP code.
- No network-loaded textures, runtime model downloads or mandatory GPU context.
- Keep generated runtime atlases compact; source meshes and high-resolution authoring textures stay outside the embedded VST3 payload.
- Every integration commit must pass Windows and Ubuntu builds plus the artwork audit. DAW runtime validation remains a separate requirement; CI success is not proof of FL Studio runtime compatibility.

## Exit criteria
A model group is ready to integrate only when its source file, license note, dimensions/pivot, reference render, optimized atlas and fallback have all been reviewed. Do not label the interface full 3D until mesh-derived assets are actually integrated and verified.
