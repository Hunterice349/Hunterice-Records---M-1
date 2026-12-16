# M-1 3D model assets

This directory is reserved for source 3D assets for the M-1 enclosure and controls.
No model is considered integrated merely because it is placed here.

## Accepted source formats
- Preferred interchange: glTF 2.0 binary (`.glb`) or glTF (`.gltf` with its referenced textures).
- Optional authoring source: Blender `.blend`.
- FBX/OBJ may be retained as source, but must be converted and validated before runtime use.

## Required asset groups
- `chassis/`: front plate, wood side cheeks, rear/side depth geometry.
- `knobs/`: Color, Scratch, Mix A/B, Pan A/B.
- `buttons/`: D, MK, BPM arrows and DU.
- `displays/`: BPM bezels and waveform glass/bezel assemblies.

## Integration policy
The current JUCE editor remains the production fallback. The first 3D rollout should use offline-rendered, transparent sprite sequences/atlases generated from approved meshes, not a mandatory real-time GPU renderer. This keeps rendering deterministic and avoids introducing OpenGL/context failures in FL Studio.

For each model provide:
- real-world dimensions in millimetres and a documented origin/pivot;
- named materials with packed, local textures (no external network dependencies);
- neutral, front-facing reference render;
- license/source note;
- a matching fallback image.

Do not add large raw textures to the VST3 binary. Generate optimized atlases at build preparation time and keep source models outside the plugin's embedded runtime payload unless explicitly required.
