# M-1 DU model research — 17 December 2026

This document distinguishes models that produce separate audio from models or
classifiers that only label the content. The UI must never label a generated
stem as an instrument unless the selected separator actually generated that
audio output.

## Findings

### 1. Standard offline baseline: Demucs `htdemucs`

- Outputs: drums, bass, other, vocals.
- The existing M-1 helper uses the official local checkpoint and does not
  download packages or weights.
- Keep this as the reliable fallback and do not change its output contract.

Upstream: https://github.com/facebookresearch/demucs

### 2. First expanded model: Demucs `htdemucs_6s`

- Outputs: drums, bass, other, vocals, guitar, piano.
- Official checkpoint signature: `5c90dfd2-34c22ccb.th`.
- This model is experimental. The upstream README reports that guitar is
  reasonably usable in quick tests, while piano has substantial bleed and
  artifacts.
- It does not split electric/acoustic/clean/distorted/lead guitars, nor
  synth lead/pad/pluck/arpeggio, nor individual bass types.
- M-1's offline helper now recognizes this checkpoint and validates all six
  outputs. The plug-in's current four-channel mixer is not yet wired to these
  two extra outputs.

Upstream model list:
https://github.com/facebookresearch/demucs/blob/main/demucs/remote/files.txt

Upstream caveat:
https://github.com/facebookresearch/demucs/blob/main/README.md

### 3. Wider instrument catalog candidate: ZFTurbo / MVSep Mega 53 (BS-RoFormer)

The published model has 53 named output classes, including examples such as:
acoustic guitar, electric guitar, bass, drums, kick, snare, hi-hat, piano,
digital piano, organ, keys, synth, strings, violin, cello, brass, saxophone,
flute, lead vocal and backing vocal.

Important limits:

- It is a much heavier model than the four/six-stem Demucs baseline. Public
  model notes indicate a large memory requirement; a local workstation with
  a suitable GPU is preferable. A low-spec CPU-only laptop should not be
  assumed to run it comfortably.
- The 53 outputs are not guaranteed to be mutually exclusive or to sum back
  to the original mix. Some stems may overlap.
- The upstream release notes say the multi-model may be less accurate for an
  individual instrument than a dedicated model. A sensible pipeline is to
  detect likely instruments first, then optionally run a dedicated extractor
  for a selected target.
- The model's labels do not imply every requested subtype exists. It has a
  generic `synth` class, not separate synth lead, pad, pluck, arpeggio or
  sequence outputs; it does not promise a distinct 808 or sub-bass stem.

Model source and release:
https://github.com/ZFTurbo/Music-Source-Separation-Training
https://github.com/ZFTurbo/Music-Source-Separation-Training/releases

The repository includes an MIT license. Before redistributing model weights
inside M-1, retain the exact upstream notices and confirm the checkpoint
release's own license/attribution, not only the source-code license.

### 4. Drum sub-separation candidates

The ZFTurbo model registry lists dedicated drum-separation checkpoints with
outputs such as kick, snare, toms, hi-hat and cymbals. This is a more realistic
route to drum-part separation than pretending the four-stem drums output
already contains individual drum channels.

Candidate model registry:
https://github.com/ZFTurbo/Music-Source-Separation-Training/blob/main/docs/pretrained_models.md

The specific checkpoint, runtime, license, output names and CPU/GPU behavior
must be pinned and tested before adding it to M-1. A drum-only model cannot
be assumed to preserve a complete mix on its own.

### 5. Classifier / tagging layer

An audio classifier can suggest that an `other` or `guitar` stem contains
electric guitar, strings, organ or synthesizer. It does not isolate those
sources. Treat such results as tags and confidence scores until a dedicated
separator returns a validated WAV.

## Proposed M-1 rollout

1. Preserve Standard `htdemucs` unchanged.
2. Finish the Advanced six-stem integration (guitar and piano) with dynamic
   stem descriptors, mixer controls, per-stem export and drag sources.
3. Add an optional instrument-detection pass over `other` and the six-stem
   residuals. Display likely instrument names as suggestions, not audio tracks.
4. Prototype Mega 53 as a separate optional workstation mode. Check actual
   model size, memory, runtime, checkpoint license, and overlapping-stem
   behavior before shipping.
5. Add specialist extraction (for example kick/snare/hi-hat) only after
   validating a specific checkpoint on representative user mixes.

## Safety / regression requirements

- All model weights remain user-selected local files; no hidden download.
- A missing Advanced model must not disable Standard mode.
- Every run writes to a new result directory and never overwrites earlier
  stems.
- Every WAV is validated for format and duration before the set is published.
- A cancelled or failed run leaves the source deck and previous exports intact.
- Test Windows VST3, then manually verify drag/drop in FL Studio before
  claiming automatic Channel Rack or Playlist insertion.
