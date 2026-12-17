# M-1 DU Advanced Separation — implementation plan

## Safety boundary

This work is isolated on `feature/m1-du-advanced-separation`, based on
`work/m1-stage5-scratch-20261217`. Do not merge to the stable branch until
Windows VST3 builds and regression checks pass. Preserve the existing
Separate Deck A / Separate Deck B commands, local/offline model selection,
output-folder selection, cancellation, source-revision checks, and four-stem
mixer as the fallback path.

## Current branch progress (17 December 2026)

Implemented in this isolated feature branch:

- DU menu now stores a Standard / Advanced selection.
- Standard selects the official local `htdemucs` checkpoint.
- Advanced selects the official local `htdemucs_6s` checkpoint and validates
  all six output WAVs.
- Guitar and Piano are exposed as direct raw-WAV drag sources in the stem
  panel. The existing four-stem mixer and processed export remain unchanged.
- The helper's unit tests cover the six-output contract and required local
  checkpoint. CI is building this branch on Windows and Linux.

Not yet complete:

- Guitar/Piano gain, mute, solo and processed export inside the plug-in.
- Dynamic six-channel playback/mixer state.
- FL Studio manual validation. Direct file drag is implemented, but automatic
  Channel Rack or Playlist insertion is not claimed.
- Mega 53 or specialist kick/snare/hi-hat models. See
  `docs/DU_MODEL_RESEARCH.md`.

Do not merge this draft branch until the latest Windows and Linux VST3 jobs
pass and FL Studio regression testing is complete.

## Product behaviour

- Keep the two source actions: Separate Deck A and Separate Deck B.
- Add an explicit mode selector: Standard and Advanced.
- Standard remains the current four stems: Drums, Bass, Other, Vocals.
- Advanced must expose only stems actually produced by the selected model.
  The first realistic extension is a compatible six-stem Demucs model that
  adds Guitar and Piano; it must not pretend to isolate subtypes that the
  model does not output.
- Instrument-family labels such as electric/acoustic/clean/distorted guitar,
  kick/snare/hi-hat, synth lead/pad/pluck/arp, electric/synth/808 bass,
  strings/choir/brass, and drum-machine parts are a later classification/
  source-separation layer. A classifier may label or suggest a family, but
  it must not be presented as an isolated audio stem unless a model actually
  generated that isolated waveform.
- Allow selecting which available stems to export. Keep the full set in the
  output manifest and avoid destructive overwrite of prior results.

## DAW delivery

- After a successful separation, validate every WAV and its duration against
  the source before publishing the set.
- Provide one clearly named drag target per produced stem, plus an
  "Export selected" action.
- File drag-and-drop is the safe cross-DAW contract. In FL Studio, the user
  can drop each WAV onto the Channel Rack to create a Sampler channel, then
  place/program it in Patterns. Dropping onto Playlist creates an audio clip.
- A VST3 plug-in cannot universally force a host DAW to create Channel Rack
  channels or place clips in its Pattern/Playlist. Do not claim automatic
  host insertion unless a documented host API or verified FL Studio-specific
  integration is implemented. Preserve user-controlled drag-and-drop as the
  fallback.

## Implementation stages

1. Model/output contract: add model metadata and a manifest that records
   model name, available stems, source deck, source duration, and files.
2. Advanced model support: add the six-stem model only after confirming its
   official checkpoint filename and compatibility with the installed Demucs
   runtime. Keep CPU/offline operation and cancellation.
3. Dynamic stem data: replace fixed four-element assumptions in the mixer,
   import/export jobs, parameter state, and drag targets with a bounded
   stem descriptor list. Keep the four-stem preset and parameter IDs
   backward-compatible.
4. UI: retain Separate Deck A/B; add Standard/Advanced and checkboxes for
   available stems; show truthful model/runtime diagnostics.
5. DAW export: generate unique filenames and per-stem drag sources; preserve
   source timeline and avoid overwrites.
6. Tests: test four- and six-stem manifests, missing/invalid stems,
   duration mismatch, cancellation, stale source replacement, duplicate
   output protection, and WAV export. Run Windows VST3 and Linux build jobs.

## Acceptance criteria

- Existing Standard DU works unchanged when Advanced is unavailable.
- Missing Advanced model never triggers a network download and never blocks
  Standard mode.
- No fake Guitar/Piano/Synth/Pads stems are produced by relabeling Other.
- A failed or cancelled run leaves previous valid output untouched.
- The DAW export flow is tested in FL Studio before describing Channel Rack
  insertion as automatic.
