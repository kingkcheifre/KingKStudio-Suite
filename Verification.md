# KingKStudio Suite v1.1.0 — Release verification

The isolated full installation returned 0. All 687 managed files matched the manifest. All three suite editors loaded without scrollbars at 1360×768. The cabinet importer grouped 30 WAV files into 15 cabinets.

## Final checks

- Source coverage passed. All 5,126 archived files matched the staged originals at packaging. The ZIP includes the four projects, PowerShell and Inno scripts, dependencies, factory assets, licenses and notices. CMake configured all four. NAM builds from its source files directly. No bit-for-bit rebuild was attempted.
- An isolated test executable linked against the DAW build imported two MIDI tracks and replaced KingKDrums with Kars through the Beat Rack drop handler. Both pitches, start times, durations, velocities, channel identity and mixer assignment survived replacement and project reopen.
- Metronome enabled and disabled renders of the same synthetic arrangement were non-silent and identical at 48 kHz, 24 bit. Both WAVs had SHA-256 a914b9ee08271b3e67d00ec054b0f8a03893423da0f7255f546814c7b8492bb4.
- In a redirected 1.0.2 beta QA installation upgraded with the release installer, settings, project, preset and Custom Packs fixtures survived. The upgraded VST3 and VST2 instruments loaded. This test excludes global registration, physical devices and listening tests.

This report supersedes the staging notes inside the immutable source archive.
## Installed automated checks
- OK buffer preference
- OK click level
- OK first free
- OK middle pan
- OK extend + edge
- OK shorten
- OK clip clipboard
- OK undo
- OK redo
- OK erase
- OK erase undo
- OK note handle extended
- OK note handle shortened
- OK note copy
- OK sample assignment
- OK KKD assignment
- OK FX identity
- OK dedicated rack migration
- OK live instrument
- OK random preview
- OK arp
- OK native lowest free
- OK session recall
- OK hosted recall
- OK recent
- OK WAV both cycles
- OK layout 0
- OK layout 1
- OK layout 2
- OK layout 3
- OK layout 4
- OK layout 5

