# M-1 DU and Sampler Editor Implementation

## Baseline and safety rules

- Work on `work/m1-du-sampler-ui-20261215`, based on the successful Color/Scratch branch.
- Do not modify `main` or overwrite the known-good baseline.
- Preserve the existing MASHUP workflow, two-deck loading, DAW file drop, BPM matching, Match Key, Mix and Pan.
- No DJ-mode feature creep.
- Heavy analysis and file rendering must run away from the real-time audio callback.
- Do not report a feature as complete until its processing path exists and Windows VST3 CI passes.

## DU: real source separation, not a frequency-EQ mock

The current DU button is only a placeholder. A genuine multi-instrument split needs a source-separation engine. Frequency-band filters alone cannot reliably distinguish vocals, guitar, piano, bass and drums because their spectra overlap.

The engine is to be isolated behind a DU service interface. It will:
1. Snapshot the selected deck's decoded audio without blocking the audio thread.
2. Run offline analysis/rendering on a worker thread with cancellation and progress.
3. Produce individually addressable stems and metadata.
4. Keep source audio unchanged and permit A/B auditioning.
5. Export each stem as a standard audio file.
6. Retain the original mix as a fallback and handle failure without damaging the loaded deck.

A high-quality model-based engine must be local/offline and separately versioned from the small VST3 binary. The plug-in must clearly identify which engine/model is active; a DSP fallback must never be labelled as clean instrument separation. No cloud service or internet connection is required at run time.

## Sampler/Mashup direction

The two decks remain the macro layer for BPM and key alignment. The display becomes the detailed editing layer.

Planned display tools:
- Reverse playback for a selected region or deck.
- Pitch control with duration preservation (time-stretch/pitch-shift separation).
- ADSR controls: attack, decay, sustain and release.
- Horizontal waveform zoom with the mouse wheel and a stable zoom anchor.
- Region selection, moving and reordering with mouse/keyboard controls.
- Region boundaries and playhead remain in the same coordinate system while zooming/resizing.
- MIDI note input and sample triggering, with note/velocity mapping and state recall.

The MIDI sampler work must not change the existing two-deck MASHUP playback path. Host MIDI support is enabled only with a real note-to-sample voice path and a tested release envelope.

## Visual alignment and host interaction

- Use one normalized chassis coordinate system and one uniform scale/offset for every control and hit area.
- Keep knob artwork centered and consistently sized; do not rotate a perspective-rendered whole knob image as a substitute for a proper rotary animation.
- Separate the static knob body from its moving indicator/cap when the artwork supports that split; if it does not, prepare a correct sprite/overlay asset rather than masking the mismatch with arbitrary offsets.
- Preserve the editor when handling supported file drops. A plug-in cannot override every DAW's own window-lifecycle policy, so FL Studio behavior must be validated in-host.
- File drop and MIDI/sample import must be asynchronous and must not invoke blocking dialogs from the audio thread.

## Delivery sequence

1. DU engine interface, worker lifecycle, progress/cancel/error handling, and safe stem storage.
2. Local separation backend and export/audition UI; validate reconstruction and stem quality with real material.
3. Scratch interaction and waveform region editor.
4. Screen tools: reverse, pitch-preserving duration, ADSR and zoom/reorder.
5. MIDI sampler voice path and DAW piano-roll validation.
6. Visual alignment pass for knobs, buttons and display.
7. Windows VST3 CI, artifact inspection, then FL Studio validation.

## Acceptance checks

- Existing deck import, playback, BPM, Match Key, Mix and Pan remain functional.
- No audio-thread allocations or blocking analysis.
- Failed/cancelled DU does not replace or corrupt the original source.
- Stems can be soloed, muted, auditioned and exported.
- Reverse does not mutate the source audio.
- Pitch changes do not unintentionally change region duration.
- ADSR release completes without clicks or stuck voices.
- Zoom/reorder does not desynchronize waveform drawing and mouse hit testing.
- MIDI notes trigger the intended sample/region in the host.
- The VST3 opens in FL Studio and remains stable through transport, seeking, import and editor resizing.
