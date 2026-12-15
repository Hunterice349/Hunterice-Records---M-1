# Hunterice Records M-1

M-1 is an **audio instrument**, not an insert-only effect. It is designed around two symmetrical decks for loading and combining two audio files into mashups and DJ mixes.

## Build
The original artwork is kept in `Hunterice Records - M-1.rar`. Generate compact runtime artwork before configuring:

```bash
python -m pip install Pillow
python scripts/prepare_assets.py
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target HuntericeRecordsM1_VST3
```

JUCE 8.0.10 is fetched by CMake. macOS also builds AU for Logic Pro.

## Foundation implemented
- VST3 instrument with stereo output and no audio input bus.
- Two independent audio-file decks; supported decoders depend on JUCE/platform codec support.
- Background-thread file decoding, 8–96 kHz source rates and a five-minute per-deck import cap.
- DAW-transport playback, waveform displays and seek.
- Independent MIX/PAN with 25 ms smoothing.
- APVTS state and source-file path restoration.

## Match Key validation branch
The `feature/m1-match-key` branch adds background chroma-based key estimation for both decks and a real-time duration-preserving pitch-shift stage for matching their detected tonic. This is an initial DSP implementation, not yet a release claim: detection accuracy and audible quality still require musical test material and DAW listening. The pitch shifter is bounded to safe delay memory and processes oversized host blocks in fixed-size chunks without allocating on the audio thread; the shifter advances only through the active samples of each final or full chunk.

## BPM implementation branch
The BPM stage adds per-deck onset-envelope tempo estimation during background file import, independent target-tempo controls, and tempo-ratio playback with inverse pitch compensation. Tempo detection can be ambiguous on sparse, rubato, or heavily syncopated material; its accuracy and audible quality of large tempo shifts require musical and DAW validation. The tempo ratio is bounded to 0.25x–4.0x and no analysis allocation occurs in the audio callback.

## Remaining DSP stages
Granular SCRATCH and DU stem separation remain staged for subsequent development. DU Demucs-class separation requires an optional separately versioned model/resource and cannot be treated as a small built-in feature. No fake AI processing is presented as complete. A Demucs-class model cannot fit inside a 2 MB plugin binary; it must be an optional separately versioned model/resource.

The plugin binary is targeted to be small, but the 2 MB goal must be measured on actual release builds. The artwork is optimized to roughly 0.6 MB before embedding. VST3 covers FL Studio, Ableton, Cubase, Reaper and many others. Logic Pro requires AU. AAX requires the Avid SDK and separate validation and is not included.

BPM validation: this branch contains the first integrated tempo-analysis and tempo-control implementation; release status remains subject to successful CI and audio/DAW validation.


## BPM / Match Key integration update
- Fixed the async deck-load completion callback capture that blocked the previous Windows and Linux builds.
- Editor dimensions are now stored in processor state and restored when the editor is reopened or the project state is recalled.
- Match Key now compares both analysed chroma distributions across candidate semitone shifts, rather than relying only on the two detected tonic labels. This remains a global deck transposition; it is not the later full-track morph/remix engine.
- This integration is awaiting CI and listening validation.


## Deck interaction update
- Added per-deck audio-file drag-and-drop targets on the waveform displays, with a visual drop highlight and asynchronous import.
- Added a transport-following vertical playhead to each deck waveform; it uses the deck's current source position, including tempo-ratio playback and seeking.
- Added tactile pressed-state feedback to the existing text controls and refined the Color/Scratch dial footprint and DU control placement.
- The DAW's internal browser drag source still requires host-specific validation in FL Studio; external file drag-and-drop support alone does not prove that every DAW browser forwards file drops to plug-ins.
