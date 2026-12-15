# M-1 offline DU backend

This folder contains the first real separation backend for M-1. It uses the
four-stem **htdemucs** source-separation model and produces separate drums,
bass, vocals and accompaniment ("other") WAV files.

## Offline guarantee

The helper does not download weights. It checks for the local checkpoint
`955717e8-8726e21a.th` before starting and sets offline environment flags.
If the model or the Python package is missing, it stops with an explicit error
and leaves the source audio untouched.

## Prerequisites

- Python 3.10–3.12 in a dedicated environment.
- Demucs and its PyTorch dependencies installed in that environment.
- The official htdemucs checkpoint already present in a local model directory.
- A PCM WAV input (M-1 will export its decoded deck audio to WAV before invoking
  this helper in the subsequent UI integration stage).

The model is deliberately not copied into the VST3 binary. It is large and has
its own licensing, storage and versioning requirements.

## Run

```bash
python tools/du/m1_du.py \
  --input "/path/to/source.wav" \
  --output "/path/to/stems" \
  --model-dir "/path/to/local/demucs-models"
```

Successful output is published atomically in a new `<output>/<input-name>/` folder:
- `drums.wav`
- `bass.wav`
- `other.wav`
- `vocals.wav`
- `manifest.json`

All four files are checked before publication. Existing result folders are never
overwritten. A failed run leaves the source WAV and any previous result folder
untouched. The current M-1 work branch embeds this helper in the VST3 and connects
the DU button to a background worker. In the plug-in, choose a local model
folder, choose an output folder, then select Deck A or Deck B from the DU menu.
The editor remains open while processing. The first integration reports the
result folder in the status display; individual stem audition, per-stem gain,
cancellation and in-screen stem management are still follow-up work.
