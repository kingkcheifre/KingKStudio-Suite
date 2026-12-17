# KingKStudio Suite v2.0.1 — production verification

## Windows x64

- Installed the full suite into a new isolated Suite2 location. Verified the installed Crown 2.0.1 marker and compared the six updated binaries with staging. Both package types include the integrated updater.
- Installed the smaller patch over the earlier owner build, restored v2.0.0, verified the six original binaries and marker, then applied it to the stock installation. No global plug-in paths are patch targets.
- Passed all 45 focused DAW assertions, including Mixer identity, routing, Layer behavior, persistence and Playlist checks. Hosted editor fit passed for KKG, KKD, KKV, Crown Guitar and Crown Bass at 1360 × 768. The gallery uses the installed application.
- A disposable content profile indexed a synthetic NAM structure, drum WAV, zipped cabinet impulse and an existing FluidR3 bank. Duplicate NAM, invalid NAM and an unchanged second scan passed. These checks establish discovery, not subjective sound quality or compatibility with every third-party bank.
- Eight synthetic offline package and recovery checks passed. Stable-release fixtures treated v2.0.1 as current, skipped a newer prerelease and selected the full installer for a newer stable build. The integrated client reached the public latest-release endpoint before publication and correctly offered no downgrade from 2.0.1.
- Checked the DAW, helper and installer version contract. Setup probes omit live Windows registration and shortcut changes. User installation, hardware ASIO, live MIDI, listening tests and a full clean-room suite rebuild were not repeated.

## Scope

Setup is unsigned. External KKD kit interruptions and rimshot/velocity inconsistencies remain deferred. Content checks are preliminary and never confer redistribution rights. See LIMITATIONS.md and Expand.md. The patch contains the DAW, helper, version marker and the affected suite-local guitar and drum components. It does not include the factory banks.
