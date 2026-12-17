# M-1 scratch and rotary control correction

This update addresses three editor-level issues reported during the user's build test.

- Waveform scratching now begins from any left-click position on a loaded waveform. Dragging moves the scratch head; releasing commits the new position and returns to normal playback. A simple click remains a seek operation.
- All six rotary controls now use a full 360-degree rotary range. Their satin-metal face is rendered with radial brushing and a rotating inset indicator, matching the supplied metal-knob references.
- The DU control now renders as a round brushed-metal button with a dark bezel and bold DU mark, based on the supplied reference, while preserving the existing click callback and press animation.

No parameter IDs, audio routing, processor state format, deck playback engine, or DSP algorithms are changed. This is a UI/input correction; CI compilation and automated tests do not replace runtime validation in FL Studio.
