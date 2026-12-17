# M-1 Stage 5 — Scratch

## Implementation

- Track A and Track B support independent waveform touch/drag scratch gestures.
- Mouse-down captures the selected source position and enters scratch playback; drag updates the source head and signed velocity; mouse-up commits the final source position and returns to the deck's BPM-aligned playback clock.
- Positive movement plays forward, negative movement plays backward, and a stationary touch holds the source head.
- The Scratch control scales gesture sensitivity without changing the deck BPM or the DAW transport tempo.
- Scratch gestures use bounded Catmull–Rom cubic interpolation for fractional source positions. Normal playback and processed-stem export retain their existing interpolation paths.
- Cubic interpolation wraps correctly across loop boundaries, remains bounded by its four-point neighbourhood, and rejects non-finite positions.
- Scratch reads are selected independently for each deck and also apply when a separated stem set is active.
- Existing host-seek detection, deck revision tracking, source-position re-anchoring, and transition fades remain in place to avoid stale positions and clicks when entering or leaving scratch mode.

## Regression coverage

The deterministic DSP suite covers:
- reverse and forward loop reads;
- reverse/forward interpolation across loop seams;
- non-finite position rejection;
- gesture position and velocity sanitization;
- cubic interpolation of a linear ramp and exact integer samples;
- non-loop boundary behavior;
- loop-seam consistency and bounded output;
- DC stability during fractional movement.

## Host acceptance still required

CI can validate compilation and deterministic helper tests, but it cannot simulate a user's mouse/trackpad feel or verify a particular DAW's event delivery. On Windows, verify in FL Studio:
1. Load audio into both decks and start playback.
2. Click and drag each waveform in both directions; confirm forward/reverse audio follows the gesture.
3. Hold the pointer still; confirm the source head holds instead of running away.
4. Release; confirm playback resumes from the final scratch position at the deck's current BPM-aligned rate, without a position jump or click.
5. Repeat with looping disabled, looping enabled, and a loaded four-stem set.
6. Repeat at 44.1, 48, and 96 kHz and with small and large host audio blocks.
7. Confirm the Scratch sensitivity control changes gesture response and does not alter BPM or the DAW transport.

The plugin does not claim to emulate a physical motorized turntable or timecode-vinyl interface. The current interaction is direct waveform scratching inside the plugin.
