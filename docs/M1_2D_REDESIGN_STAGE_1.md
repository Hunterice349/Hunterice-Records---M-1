# M-1 Interface Volume Pass — Stage 1

This stage introduces a restrained 2.5D volume pass in the existing JUCE 2D renderer. It does not claim mesh-based 3D: no OBJ/FBX/GLB/GLTF/BLEND models are currently present in the repository. The approach avoids a new real-time 3D context and keeps the editor host-safe.

## Visual direction
- Deck A waveform: blue.
- Deck B waveform: violet.
- Both waveform panels use a dark display area, restrained grid, and a thin neutral frame.
- Main Color and Scratch dials are larger than the four Mix/Pan dials.
- The six main dial controls now use a layered volume renderer: cast shadow, dark metal shell, bevelled rim, clipped supplied face artwork, radial machining ticks, raised centre cap, and live illuminated value pointer/arc. The supplied artwork remains stationary. A gradient-based fallback remains available when an image is missing. This is a 2.5D shaded control, not a mesh-based 3D model.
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

The six dial images, DU button, D buttons, MK buttons, left/right BPM arrows, BPM screen, and both deck display images are prepared by the asset pipeline and compiled into JUCE BinaryData. The six dial renderers display supplied artwork with live value indicators; the image buttons preserve their original callbacks; BPM labels remain editable and retain tempo updates; waveform skins remain behind live waveform rendering and the visual-only clear/restore interaction. Missing image resources retain safe fallbacks. The dial treatment is 2.5D shaded rendering; the supplied button and screen skins are still 2D artwork. The front chassis is integrated through the asset-preparation step and compiled as `Case.jpg`.

## Waveform interaction
- Left-click on a loaded waveform seeks; dragging near the playhead performs scratch interaction.
- Right-click toggles the waveform display between visible and cleared.
- Clearing the display is visual only: it does not unload the track, stop playback, delete audio, or remove stem data.
- Right-click again restores the waveform display.
\n## Volume pass — Stage 1\n- Implemented entirely in the existing JUCE paint path; no OpenGL/Vulkan context, external runtime, or new audio-thread work is introduced.\n- Six rotary controls share one renderer and retain their existing slider bounds, APVTS attachments, range mapping, mouse interaction, and exact-value editor.\n- The image face is clipped to a circular inset and remains stationary; only the value indicator moves.\n- Next visual pass: physically raised D/MK/arrow/DU button treatment and deeper display bezels, followed by a full host-resize and FL Studio visual check.\n- True mesh-based 3D requires authored/exported model assets and a separately validated rendering strategy; it is not represented as complete by this pass.\n

## Volume pass — Stage 2
- D/MK and BPM arrow image buttons now sit on a shaded metal plate with a cast shadow and inset rim; their existing image states and callbacks remain intact.
- DU uses the same raised button renderer while retaining its existing menu callback.
- BPM displays now have a metal housing, recessed glass and inner highlight while keeping editable BPM text and tempo updates.
- Deck A/B waveform panels now have a deeper machined bezel and recessed glass layer; waveform drawing, seek/scratch and visual-only clear/restore behavior are preserved.
- No new graphics context or audio processing path was introduced. This is a 2.5D treatment, not mesh-based 3D.


## Volume pass — Stage 3: unified enclosure
- Added one scale-aware enclosure frame behind the supplied front-panel artwork: a lower cast shadow, machined perimeter, fine inner lip and restrained upper/lower rail highlights.
- The chassis image is clipped to the inset body so its wood side panels and black-metal face remain the dominant surfaces; no legacy chassis art is substituted.
- The existing 16:9 resize constraint, all 19 main panel elements, child bounds, mouse hit targets, parameter attachments, waveform interactions and audio processing are unchanged.
- The enclosure is still rendered through JUCE's 2D paint path with layered lighting (2.5D). No mesh model or real-time 3D renderer is claimed or introduced.
