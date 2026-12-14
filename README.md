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
- Background-thread file decoding and 48 kHz internal buffers.
- DAW-transport playback, waveform displays and seek.
- Independent MIX/PAN with 25 ms smoothing.
- APVTS state and source-file path restoration.
- Cross-platform CI for Windows, Linux and macOS.

## Not release-complete yet
BPM analysis/time-stretch, pitch/formant Match Key, granular SCRATCH and DU Demucs-class stem separation are staged for subsequent DSP work. In this foundation, BPM arrows change the displayed BPM value only; MK and DU report that their DSP engines are not enabled. No fake AI processing is presented as complete. A Demucs-class model cannot fit inside a 2 MB plugin binary; it must be an optional separately versioned model/resource.

The plugin binary is targeted to be small, but the 2 MB goal must be measured on the actual release builds. The artwork is optimized to roughly 0.6 MB before embedding. VST3 covers FL Studio, Ableton, Cubase, Reaper and many others. Logic Pro requires AU. AAX requires the Avid SDK and separate validation and is not included.
