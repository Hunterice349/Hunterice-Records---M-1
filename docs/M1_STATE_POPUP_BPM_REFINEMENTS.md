# M-1 state, popup and BPM display refinements

- Added an explicit waveform context-menu action to remove the loaded sample from the selected deck. Clearing a deck removes its source and stem set, resets its transport/key state, and invalidates an in-flight import so a late decode cannot restore the removed sample.
- The processor state serializer already records the deck source path only when a track exists. After removal it therefore serializes an empty path; reopening the host-saved plugin state leaves that deck empty.
- D processing and stem-mixer panels remain hidden on editor creation. DU stem extraction no longer opens the stem mixer automatically on completion; the user must explicitly request the panel.
- BPM displays now draw a clean dark glass surface without the supplied baked-number bitmap. The displayed value remains live, editable and parameter-driven.

Host persistence depends on the DAW saving the plugin/project state; the plugin cannot force a host project save merely because its editor window was closed.
