# Hunterice Records M-1

M-1 is a VST3 audio instrument for building mashups and DJ-style mixes from two independent audio decks. Each deck can load and play a source file; the stereo output combines both decks.

## Build

The project uses JUCE 8.0.10 through CMake FetchContent. VST3 is built on Windows and Linux; AU is additionally enabled on macOS when `M1_BUILD_AU` is enabled.

```bash
python -m pip install Pillow
python scripts/prepare_assets.py
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target HuntericeRecordsM1_VST3
```

The cross-platform GitHub Actions workflow builds the VST3 target on Windows and Linux, runs the offline DU-helper tests, and runs the deterministic DSP test executable. A successful CI build does not by itself prove runtime compatibility in every DAW.

## Implemented functionality

### Dual decks and playback
- Two independent audio decks (A and B).
- File import through the editor and waveform drag-and-drop targets.
- Background-thread decoding; supported formats depend on JUCE and the platform codecs.
- Source sample rates from 8 to 96 kHz and a maximum import duration of five minutes per deck.
- Waveform displays, seeking, and a playhead that follows the host transport.
- Independent deck MIX and PAN controls with smoothing.
- Project-state storage for parameter values, source paths, target BPM values, stem-folder paths, and editor dimensions. Audio files and stem files remain external and must still be available at their saved paths.

### Tempo and key tools
- BPM estimation runs during background audio import. Each deck has an independent target-BPM control; playback ratio is bounded from 0.25x to 4.0x.
- Match Key performs background chroma/key analysis of both decks and applies a global semitone shift to the selected deck.
- The pitch-shift stage is designed to preserve duration and uses bounded internal delay memory without allocating in the audio callback.

These are initial DSP implementations. BPM estimates can be ambiguous on sparse, rubato, or heavily syncopated material. Key detection and pitch-shift quality, especially on complex or polyphonic material and at large shifts, still need listening validation with varied musical sources.

### Scratch
- Waveform mouse-drag interaction can temporarily take over a deck's playback head.
- Drag direction and speed control reverse/forward playback; the Scratch sensitivity control scales the response.
- The playback head is handed back to normal transport playback when the gesture ends.

Scratch is implemented in the audio engine and editor interaction. Its feel and stability still need hands-on testing in the target DAWs.

### DU stem separation
- The DU action can separate either deck into Drums, Bass, Other, and Vocals.
- Separation runs offline through the bundled Python helper and a locally installed Demucs/htdemucs environment.
- The user must supply the local `htdemucs` checkpoint (`955717e8-8726e21a.th`) and have Python with Demucs available. The helper deliberately does not download model weights.
- The four output stems are validated and published together; the editor then loads them into the selected deck.
- A four-stem mixer provides independent Gain, Mute, and Solo controls for each stem.
- DU jobs support cancellation and stale-source checks so results from an old deck source are not attached to a replacement track.

The Demucs model and Python environment are external dependencies; they are not embedded in the small VST3 binary. DU is therefore not a self-contained, one-click offline feature on a fresh machine. The model must be installed locally first.

### Processing and safety
- The audio callback processes oversized host blocks in bounded chunks and avoids allocating audio buffers in the callback.
- Deck imports, key analysis, stem loading, and DU separation run on worker threads.
- Asynchronous operations check cancellation and/or source identity before publishing results.
- The output path includes a master peak-control stage.

## Validation status and known limitations

- Latest recorded cross-platform build: **Build #190**, Windows and Linux successful. It built the VST3 target, ran DU helper validation/tests, and ran the deterministic DSP tests.
- CI success confirms compilation and the automated tests that are part of the workflow; it is not a substitute for listening tests or loading the plugin in FL Studio, Ableton Live, Cubase, Reaper, or Logic Pro.
- FL Studio runtime behavior, DAW-specific browser drag-and-drop, transport behavior across hosts, and the tactile feel of Scratch still require hands-on host validation.
- Match Key and BPM quality need musical listening tests across different genres and source material.
- DU requires the external Python/Demucs installation and local checkpoint described above.
- The release binary size has not yet been measured and recorded here. The project should be checked against the intended 5–10 MB target using the packaged release artifact, not inferred from source or artwork size.
- AAX is not included; it requires the Avid SDK and separate validation.

## Current development principle

Changes should remain narrowly scoped, preserve the working audio architecture, and be followed by the Windows/Linux CI workflow. A compiled build is reported separately from DAW runtime validation.
