# KingKDrums 1.0.5 production path

The native MuldjordKit factory profiles use the processing in
`src/ProductionDSP.h`. The original multichannel recordings remain unchanged.
Existing licensed fallback articulations remain available where the native kit
does not provide a matching recording.

The instrument balances close microphones separately from the recorded
overheads and room. The opposite kick microphone is polarity corrected and
attenuated, and the snare bottom uses its inverted input setting. The optional
kick trigger is off by default. Kick and snare reinforcement uses parallel
filtered bands of the same strike, without an added sample or delay.

Each strip has a role-specific high-pass and EQ, envelope-based compression,
transient shaping, and optional saturation. The dynamics blend two reduction
curves. The master applies one linked gain to all output returns. Raw Studio
uses a lighter setting, and Classic Metalcore is the fresh-instance default.

Saved states without the production revision retain their original processing.
Selecting a factory profile enables the current revision. The revision is
saved with subsequent project and preset states.

The offline render harness is available in `src/ProductionRender.h` when
`KKD_CHECKS` is enabled. `KKD_RENDER_DIR` and `KKD_MIDI_DIR` select the
destination and existing factory MIDI directory. `KKD_PROBE_RENDER=1`
renders isolated velocity probes. `KKD_LEGACY_RENDER=1` renders the prior
processing for comparison. `KKD_ONLY_PROFILE` and `KKD_ONLY_MIDI` restrict
the render set.

`KKD_MULDJORD_CHECK=1` exercises the native mappings and split returns.
`KKD_LIVE_CHECK` can point to an existing MIDI file for a short audio-device
callback measurement. The test host needs the native factory bank in its
working directory under `bank`, or in the installed suite's
`PrivateRC1Bank` directory.
