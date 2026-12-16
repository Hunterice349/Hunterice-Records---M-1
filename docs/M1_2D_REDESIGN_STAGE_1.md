# M-1 2D Redesign — Stage 1

This stage deliberately uses a flat 2D interface. No new chassis, perspective artwork, 3D knobs, or 3D button models are introduced.

## Visual direction
- Deck A waveform: blue.
- Deck B waveform: violet.
- Both waveform panels use a dark display area, restrained grid, and a thin neutral frame.
- Main Color and Scratch dials are larger than the four Mix/Pan dials.
- Knobs and buttons are drawn as flat 2D controls for this stage. The supplied metallic knob/button images are reference material for a later artwork pass, not rendered as 3D in this stage.
- The supplied black-metal front chassis with wooden side panels is the only accepted chassis source for this branch. CI converts `Assets/Chassis/M1_chassis_front.webp` to the compact `Assets/Case.jpg` BinaryData image before building. The legacy archive chassis is not used as a fallback; a missing new chassis fails asset preparation rather than silently mixing enclosure designs.

## Uploaded reference material
The conversation supplied:
- Track A.png — blue deck waveform/display reference.
- Track B.png — violet deck waveform/display reference.
- Polish_20261215_072450993.png — D button reference.
- Polish_20261215_072517037.png — BPM display reference.
- Polish_20261215_072538178.png — BPM decrement arrow reference.
- Polish_20261215_072558378.png — BPM increment arrow reference.
- Polish_20261215_072619357.png — MK button reference.
- Polish_20261216_155958956.png — large dial reference.
- Polish_20261216_160113354.png — smaller dial reference.
- Polish_20261216_160202648.png — DU button reference.

The knob and button images are documented as design references and are not yet integrated into the compiled BinaryData resources. The front chassis is integrated through the asset-preparation step and compiled as `Case.jpg`.

## Waveform interaction
- Left-click on a loaded waveform seeks; dragging near the playhead performs scratch interaction.
- Right-click toggles the waveform display between visible and cleared.
- Clearing the display is visual only: it does not unload the track, stop playback, delete audio, or remove stem data.
- Right-click again restores the waveform display.
