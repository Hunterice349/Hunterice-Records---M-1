# M-1 3D asset integration plan

## Current baseline
The editor uses JUCE 2D painting with the supplied front chassis image and layered 2.5D treatment.
A genuine beveled OBJ chassis blockout is now checked in at
`Assets/Models/chassis/M1_chassis_blockout.obj`, generated reproducibly by
`tools/3d/generate_m1_chassis.py`. It is a dimensional source model, not yet runtime-integrated
or a final production enclosure.

## Chassis model progress
The current blockout has a 452 × 290 × 63 mm envelope, ten named objects, beveled edges,
a full top aluminium plate, walnut side cheeks, a rear rail, bottom support and four fasteners.
Stage 1 refinement now also includes a procedural panel-hardware source at
`Assets/Models/panel/M1_panel_hardware.obj`: six rotary collars, two waveform bezels,
two BPM surrounds and nine button mounting bases. These are raised accessory meshes, not
boolean cut-outs. Still required: verify dimensions against approved mechanical references,
add actual connector/control cut-outs and joinery, create reviewed renders, and approve materials.

## Rendering strategy
1. Author and approve source meshes outside the runtime plugin.
2. Validate topology, dimensions, materials and pivots.
3. Render meshes offline into transparent angle/lighting sprite atlases.
4. Load optimized atlases through the existing JUCE BinaryData pipeline.
5. Keep current 2D artwork as fallback.
6. Consider real-time 3D only after a separate prototype proves stable in FL Studio.

## Model order
1. Chassis assembly (blockout exists; refinement and approval remain).
2. Six rotary controls with consistent scale, pivot, materials and 360-degree renders (mounting collars are now defined).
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
integrated and verified in target DAWs. The current OBJ remains a blockout and is not that milestone.


## Stage 2 — rotary and push-button source geometry
A reproducible generator now creates six distinct rotary control assemblies and nine
push-button assemblies in `Assets/Models/controls/M1_controls.obj`. Rotary parts include
knurled side walls, machined lower rims, inset caps, pointer inserts and centre medallions.
Push buttons include plungers, bezels and caps for both D, both MK, four BPM arrows and DU.
This is source geometry arranged as a review/export asset sheet; it is not yet a rendered
sprite atlas and has not replaced the JUCE controls. Runtime bindings and parameter IDs
remain unchanged. Next in this stage: author/validate switch and display assemblies, render
approved meshes to optimized transparent atlases, and integrate with the existing fallback.


## Stage 3 — offline mesh rendering and first JUCE integration
The build now renders the six rotary OBJ assemblies into a transparent 24-frame-per-control
atlas and renders released/pressed states for all nine push-buttons. The six JUCE rotary
controls sample the correct 3D frame from the atlas according to their live parameter value.
The original supplied 2D images remain as fallback if the generated atlas is unavailable.
The rendering is performed offline with Pillow; the plugin does not create a GPU context.
The push-button atlas is validated but is not yet wired to the button widgets. Full chassis
and display mesh integration, final mechanical fit, and DAW runtime review remain open.
