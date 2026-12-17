# M-1 offline DU (four- and six-stem separation)

M-1's offline DU helper supports two local Demucs v4 model choices:

- **Standard — `htdemucs`**: four aligned PCM WAV files (drums, bass, other, vocals).
- **Advanced model — `htdemucs_6s`**: the same four stems plus guitar and piano.

The six-stem model is an experimental upstream model. Demucs describes guitar quality as usable in quick tests but warns that the piano source has substantial bleed/artifacts. The extra outputs are therefore not guaranteed clean instrument isolation. This does not separate kick/snare/hi-hat, electric/acoustic guitar variants, synth lead/pad/pluck, or individual bass types.

The helper produces the following files according to the selected model:

- `drums.wav`
- `bass.wav`
- `other.wav` (accompaniment)
- `vocals.wav`
- `guitar.wav` and `piano.wav` (Advanced model only)

A `manifest.json` records the selected model, source duration, and exact available stem list.

## Runtime requirements

DU runs locally on the user's computer. The VST3 embeds the helper script,
but **does not bundle Python, PyTorch, Demucs, or the model weights**.

Required:

- Python 3.10–3.12.
- The `torch`, `torchaudio`, and `demucs` packages installed in that same
  Python environment.
- For Standard, the official `htdemucs` checkpoint
  `955717e8-8726e21a.th` in a local model directory.
- For the six-stem model, the official `htdemucs_6s` checkpoint
  `5c90dfd2-34c22ccb.th` in that local model directory.
- Enough free disk space for temporary source audio and four output WAV files.

In M-1, use the DU menu to select the local model folder and an output folder.
The selected model folder must directly contain the matching checkpoint. The helper accepts `--model htdemucs` (default) or `--model htdemucs_6s`; it never downloads either checkpoint. If Python is
not discoverable through PATH, set the `M1_PYTHON` environment variable to
the Python executable. M-1 never downloads packages or model weights, and
the helper sets offline environment flags before starting Demucs.

## Plug-in workflow

1. Load a source track into Deck A or Deck B.
2. Choose the local htdemucs model folder and the stems output folder from
   the DU menu.
3. Choose **Separate Deck A** or **Separate Deck B**. The DU menu now offers Standard and Advanced model selection. Advanced runs all six sources and keeps Guitar/Piano WAVs in the result folder. The existing mixer still processes the four common stems; Guitar and Piano are exposed as direct raw-WAV drag buttons rather than processed mixer channels.
4. M-1 exports the loaded deck to a temporary PCM WAV, runs Demucs on the CPU
   in a background worker, validates the selected model's output files, then imports the current four-stem-compatible set into that deck. The additional guitar/piano files from a six-stem helper run are preserved in the output folder but are not yet exposed in the plug-in mixer.
5. Open the corresponding **Stem Mixer** to adjust each stem's gain, Mute,
   and Solo controls. The controls are stored as plug-in parameters.
6. Use **Cancel running DU separation** in the DU menu to request cancellation.
   The helper watches the cancellation marker and terminates the Demucs process
   tree before the temporary working directory is removed.

The editor remains responsive during separation. A completed result is saved
under a new subfolder named after the source file. Existing result folders are
never overwritten. All stems in the selected model's manifest must have matching formats and lengths and
must match the source timeline within 100 ms before publication. The existing in-plugin
stem mixer applies gain/mute/solo and processed export to the four common stems. Guitar
and Piano are exposed as separate direct raw-WAV drag sources in Advanced mode; their
per-stem processing controls are not yet implemented.

## Offline command-line use

The embedded helper is also available as `tools/du/m1_du.py`:

```bash
python tools/du/m1_du.py \
  --input "/path/to/source.wav" \
  --output "/path/to/stems" \
  --model-dir "/path/to/local/demucs-models" \
  --model htdemucs_6s
```

The output folder must not already contain a result folder with the same input
name. Results are staged privately and published as one directory only after
all stems required by the selected model pass validation. A failed or cancelled run does not overwrite
previous results or modify the source WAV.

## Resource and session limits

- M-1 currently loads at most 300 seconds (5 minutes) from a source file.
- Current in-plugin stem playback uses four stereo floating-point buffers. Import is rejected
  when their estimated combined audio-buffer memory exceeds 448 MiB.
- The plug-in state stores the source and stem-folder paths and restores the
  stem set when the session is reopened. Keep the output folder in place; if it
  is moved or deleted, M-1 cannot restore those external stem files.
- If the model, Python environment, or required packages are unavailable,
  DU reports an actionable error and leaves the original deck audio intact.

## Validation

The CI workflow compiles the helper and runs deterministic tests for both model output contracts in
`tools/du/test_m1_du.py` on Windows and Linux. These tests cover input/model
validation, output publication, duration/format checks, preservation of
existing results, and cancellation signaling. CI does not contain the large
official model checkpoint and therefore does not replace a real local
Demucs smoke test on a user's machine.

## Processed stem export and DAW drag-and-drop

After a DU stem set has been loaded into Deck A or B, open the DU menu and choose the
matching Stem Mixer. Use **Export Processed Stems** to render four independent WAV files
into the configured stems output folder, under `M-1 Deck A Processed` or
`M-1 Deck B Processed`.

The offline render snapshots the current deck settings and applies:

- Stem Mixer Gain, Mute, and Solo state for each stem.
- The deck's Match Key semitone shift and pitch compensation for its current shared-BPM
  playback ratio. The rendered WAV duration follows that deck's current shared-duration
  playback setting.
- The deck D Rack compressor, EQ, limiter, and transient controls when enabled.
- Color, deck Mix gain, and Pan.

When rendering individual files, nonlinear D Rack processing is run independently on each
stem. Therefore, summing the four exported files is not guaranteed to be bit-identical to
the live D Rack result, which processes the combined deck signal. The live playback path
is not modified by offline export.

Once export completes, use the matching **Drag ...** button in the Stem Mixer to start
an external file drag into a compatible DAW. In FL Studio, drop a WAV onto the Channel Rack
to create a Sampler channel, or onto the Playlist to create an audio clip. The plug-in does
not force either destination; the user chooses the drop target. Advanced Guitar/Piano buttons
drag the original separated WAVs, while the four common buttons drag the processed exports
after **Export Processed Stems** completes.

The exporter writes 24-bit stereo WAV files at the stem sample rate. The output duration is
derived from the deck's current playback ratio. Export is performed on a worker thread and
does not render inside the audio callback.
