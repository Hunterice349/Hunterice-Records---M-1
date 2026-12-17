# M-1 DU and Sampler Implementation Status

## Current baseline

- Work branch: `work/m1-du-sampler-ui-20261215`.
- Preserve the existing two-deck MASHUP workflow, host BPM synchronization, shared-duration alignment, Match Key, Mix, Pan, Color, and Scratch playback.
- Heavy separation, import, and rendering work runs outside the real-time audio callback.
- Do not claim host validation from CI alone.

## Stage 4 — DU four-stem separation

### Implemented

- Offline, local Demucs `htdemucs` backend; this is real model-based source separation, not a frequency-EQ approximation.
- The VST3 embeds the small Python adapter. The Python runtime, PyTorch, torchaudio, Demucs package, and official model checkpoint remain external dependencies.
- The DU menu selects Deck A or B, a local model directory, and an output directory.
- A background worker exports the deck to a temporary PCM WAV, invokes Demucs, validates the four aligned stems and manifest, and imports the result without replacing the original deck audio.
- The helper validates the local checkpoint, PCM input, stem formats and durations; publishes completed results atomically; protects existing result folders; and supports cooperative cancellation.
- The editor remains responsive while separation runs. A cancellation command is available from the DU menu.
- Each deck has a Stem Mixer with four independent Gain, Mute, and Solo controls. The controls are APVTS parameters and are included in plug-in state.
- Source and stem-folder paths are saved and restored with the session. Replacing a source invalidates its old stem set.
- Import has explicit limits: source audio up to 300 seconds and an estimated combined stem-buffer ceiling of 448 MiB.
- Offline processed-stem export writes four independent 24-bit stereo WAV files on a worker thread. It applies Stem Mixer Gain/Mute/Solo, Match Key and pitch compensation, shared-duration BPM playback ratio, D Rack processing, Color, Mix, and Pan.
- Four dedicated drag controls start external file drags for the exported Drums, Bass, Other, and Vocals WAV files.
- Export does not modify the live audio callback or live deck processing path.

### Runtime requirements and known limits

- Python 3.10–3.12 with `torch`, `torchaudio`, and `demucs` installed in the same environment.
- The local model directory must directly contain `955717e8-8726e21a.th`.
- If Python is not discoverable through PATH, set `M1_PYTHON` to the Python executable.
- M-1 does not download packages or model weights and sets offline environment flags for the helper.
- The model is intentionally not bundled into the small VST3 package. A local real-model smoke test is required on a computer that has the dependencies and checkpoint.
- Nonlinear D Rack processing is applied independently to each exported stem. Therefore, summing the four processed files is not guaranteed to be bit-identical to the live D Rack result, which processes the combined deck signal.
- Drag-and-drop is a standard external file drag. Track placement and acceptance are controlled by the receiving DAW and must be checked in the target host.

## Stage 4 verification

### Confirmed by CI run 316

Commit `358f312c0b29cb6a603f287c9894e07477c44127` passed the cross-platform workflow:

- Windows VST3 build — passed.
- Linux VST3 build — passed.
- Offline DU helper validation and deterministic Python unit tests — passed.
- Deterministic DSP tests — passed.
- Artifact collection — passed.

The Windows and Linux CI builds validate compilation and deterministic tests. They do not execute the official Demucs checkpoint or test FL Studio's external drag-and-drop behavior.

### Final host acceptance still required

On a Windows machine with the dependencies and model installed:

1. Open the VST3 in FL Studio and load a source into Deck A.
2. Run DU and confirm that all four stems are produced and loaded.
3. Solo and mute each stem; verify independent gain control and correct session restore after closing/reopening the project.
4. Cancel a second separation and confirm the original deck remains playable.
5. Export processed stems; inspect all four WAV files and confirm that their durations match the current shared-duration BPM setting.
6. Drag each exported WAV button into FL Studio and confirm that the host accepts each file.
7. Repeat with Deck B and with Match Key and D Rack enabled.

Until these host checks are performed, Stage 4 is code-complete and CI-green, but not yet host-validated.

## Outside Stage 4 / follow-up sampler work

These are separate sampler-editor tasks, not prerequisites for the DU separation engine itself:

- Waveform region editing, zoom, and region reordering.
- Reverse playback and pitch/time controls for selected regions.
- ADSR envelopes and region-level sample triggering.
- MIDI sampler voice path, MIDI note/velocity mapping, and DAW Piano Roll validation.
- In-host FL Studio checks for transport, seeking, resize, state recall, and drag/drop.

MIDI input is not currently enabled in the plug-in. It must only be enabled when a real note-to-sample voice path and tested release envelope are implemented.
