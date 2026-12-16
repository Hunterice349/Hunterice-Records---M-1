# M-1 2D Redesign — Stage 1

This stage deliberately uses a flat 2D interface. No new chassis, perspective artwork, 3D knobs, or 3D button models are introduced.

## Visual direction
- Deck A waveform: blue.
- Deck B waveform: violet.
- Both waveform panels use a dark display area, restrained grid, and a thin neutral frame.
- Main Color and Scratch dials are larger than the four Mix/Pan dials.
- The six main dial controls render their supplied metallic PNG artwork. A live value arc and marker are drawn independently over each image; the artwork itself stays stationary so surface details do not rotate. If a dial image is unavailable, the control retains a flat fallback drawing. This is a 2D artwork integration, not a claim of modeled 3D geometry.
- D, MK, decrement/increment arrows, BPM displays, and both waveform displays now use their supplied archive artwork. D/MK/arrows remain live image buttons with the original callbacks; BPM labels retain editing and tempo updates over the supplied screen skin; waveform artwork supplies the display frame while the centre remains a live, cleared/redrawn waveform area. Missing-image fallbacks remain safe. The DU button artwork remains integrated.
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

The six dial images, DU button, D buttons, MK buttons, left/right BPM arrows, BPM screen, and both deck display images are prepared by the asset pipeline and compiled into JUCE BinaryData. The six dial renderers display supplied artwork with live value indicators; the image buttons preserve their original callbacks; BPM labels remain editable and retain tempo updates; waveform skins remain behind live waveform rendering and the visual-only clear/restore interaction. Missing image resources retain safe fallbacks. These are 2D artwork integrations, not modeled 3D controls. The front chassis is integrated through the asset-preparation step and compiled as `Case.jpg`.

## Waveform interaction
- Left-click on a loaded waveform seeks; dragging near the playhead performs scratch interaction.
- Right-click toggles the waveform display between visible and cleared.
- Clearing the display is visual only: it does not unload the track, stop playback, delete audio, or remove stem data.
- Right-click again restores the waveform display.
