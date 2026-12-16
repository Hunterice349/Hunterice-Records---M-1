# M-1 3D asset integration plan

## Current baseline
The editor uses JUCE 2D painting with the supplied front chassis image and layered 2.5D treatment.
The first actual mesh source now exists at `Assets/Models/chassis/M1_chassis_blockout.obj`.
It is a dimensional blockout, not yet a production-ready or runtime-integrated 3D chassis.

## Rendering strategy
1. Author and approve source meshes outside the runtime plugin.
2. Validate topology, dimensions, materials and pivots.
3. Render meshes offline into transparent angle/lighting sprite atlases.
4. Load optimized atlases through the existing JUCE BinaryData pipeline.
5. Keep current 2D artwork as fallback.
6. Consider real-time 3D only after a separate prototype proves stable in FL Studio.

## Model order
1. Chassis assembly (current blockout): refine bevels, panel geometry, cut-outs and joinery.
2. Six rotary controls with consistent scale, pivot, materials and 360-degree renders.
3. D/MK/arrow/DU buttons with raised body and pressed/released states.
4. BPM and waveform display assemblies.

## Technical constraints
- Preserve editor aspect ratio, all 19 primary panel elements and hit targets.
- Preserve parameter attachments, waveform interactions and all audio/DSP code.
- No network-loaded textures or mandatory GPU context.
- Source meshes stay outside the embedded VST3 payload.
- Every code/asset pipeline change must pass Windows and Ubuntu builds plus artwork audit.
  DAW runtime validation remains separate; CI success is not proof of FL Studio runtime compatibility.

## Exit criteria
Do not call the interface full 3D until mesh-derived assets have been rendered, optimized,
integrated and verified in target DAWs. The current OBJ is a blockout and is not that milestone.
