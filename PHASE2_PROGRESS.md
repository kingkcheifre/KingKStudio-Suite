# Crown Strings — Phase 2 development checkpoint

**Base:** KingKStudio Suite v2.0.1, exact tag and commit `821289fb8f33e26a0aced2ab713cca065ad3b64c` (GitHub compare returned identical).
**Branch:** `development/crown-strings-phase-2`. No stable release, version marker, installer, branding, default DAW workspace or plugin IDs changed.

## Implemented in source

- `DAW/Source/StringTuning.h`: dependency-free tuning model. Guitar 6/7/8; bass 4/5/6; physically meaningful standard/drop presets across supported registers (guitar down to MIDI F1/29; bass down to F0/17). Examples: 6-string Drop F = F1 C2 F2 A#2 D3 G3; 8-string Drop F = F1 C2 F2 A#2 D#3 G#3 C4 F4. Custom low-to-high note names (octaves required) or MIDI numbers, validated for count, register and ascending order. Internal row 0 is the highest string. No implicit MIDI transposition; pitches remain absolute.
- `Factory.h`: existing Sound/Player integration, optional XML tuningMode/customTuning fields. Legacy XML defaults to old row and drop mapping; the new six-string bass uses B0 E1 A1 D2 G2 C3. Existing project data and patch IDs are retained.
- `Panels.h`: existing Map -> Strings, tuning and strum dialog now includes presets, disabled incompatible presets, custom tuning, and pitch preview. Existing fretboard clicking and highlighting use the exact same pitch map. Existing controls remain.
- `Strings.h`: string-aware fret mapping, playable range, string choke for modern modes, low pitch priority over overlapping MIDI 12–21 keyswitches (use CC117–119 or explicit channel for techniques in that range); legacy keyswitch behavior retained. No new humanization engine yet.
- WAV region maps retain prior 6–13 pipe-separated columns. An optional 14th column records the open-string pitch of a tagged physical string as MIDI number or note name. E.g. `29|32|29|1|127|F1_Down_Take1.wav|4|6|1|1|0|0|1|29`. This is an illustrative manifest row, NOT bundled audio. New routing prefers recorded tuning affinity and close roots while retaining existing generic bank fallback; tagged tuning-aware regions over 3 semitones from their recorded root are rejected in modern mode. Existing maps and legacy behavior stay supported.
- `StringPlugin.cpp`: existing CrownGuitar/CrownBass VST3 targets share tuning mapping, custom editor and APVTS state. Old bass `stringCount` parameter (4/5) is retained unchanged for old host automation/state; appended `bassStrings` selects legacy/4/5/6. New parameter IDs are appended; no change to existing plugin identifiers. Unavailable host-automated tunings fall back to native standard; tooltip reports effective tuning. Native DAW dialog refuses invalid presets/custom text.
- `DAW/tests/StringTuningTest.cpp`: standalone C++20 tests; registered as `crown-string-tuning` in CMake.
- `Main.cpp`: additional existing Windows `--crown-check` QA assertions for XML preset/custom recall, low bass and Drop F fret mapping. These integration assertions have not been executed in this environment.

## Tests actually executed

From repo root:
```
g++ -std=c++20 -Wall -Wextra -Werror -pedantic -O2 DAW/tests/StringTuningTest.cpp -o /tmp/kks-tuning-test
/tmp/kks-tuning-test
```
PASS: 135 configuration/preset/legacy matrix cases, plus custom parsing and validation, fret range, keyswitch and metadata assertions. Also passed AddressSanitizer and UndefinedBehaviorSanitizer with `ASAN_OPTIONS=detect_leaks=0` (LeakSanitizer unavailable under the execution sandbox). Tests compile the dependency-free tuning module, not the JUCE integration.

## Blockers and next steps

1. GitHub tracked source was read at the verified tag. Its release documentation explicitly requires the complete Windows source archive `KingKStudio-Suite-V2.0.1-Source.zip` (SHA256 `24893899122a98746a6dfd3005aaabf9fff384aefae93219bb8b290ddff74421`) for JUCE, TSF, assets, factory media and other dependencies. The GitHub connector could not retrieve `DAW/vendor/tsf.h` or either factory `Strings/*/regions.txt` from the tag. Direct Git access was blocked by connector credentials/network. No Windows build or installer has been produced.
2. Obtain and verify the release source archive, overlay this branch's changed files on its exact base, then build with the Windows x64 instructions in BUILD.md. Do not copy obsolete KingKGuitar or DAW root source. Run CTest and the installed DAW's existing `--crown-check` with KKS_PREVIEW=1 and an isolated test profile. Verify the new UI (native dialog and VST3), parameter/state recall, automation, old projects, audio outputs, and existing Crown tests. Fix any compiler or runtime errors before owner testing.
3. Inventory factory samples (both instrument types, tuning, physical string, pitch, articulation, direction, velocity, round-robin). Record/source suitably licensed actual DI multisamples for extended-range and low-tuned guitar/bass. Add the 14th field and keep root shifts small. Generic fallback remains to avoid unnecessarily silencing legacy content and may sound artificial at extreme transpositions; no claim of Drop F clarity until recordings exist and listening/PCM tests pass. No sample packs or source audio embedded in this branch.
4. Add coverage diagnostics and listening fixtures (clean DI and through KKG) for E Standard through Drop F, every string count, clean and palm-muted attacks. Validate round robin, notes in chords, sample lookup, sustain, release, MIDI keyswitches and pitch-domain edge cases. Add per-string sample lookup integration tests using synthetic WAV fixtures and actual banks.
5. Reference audio is owner-provided quality benchmark, not material to copy. Phase 3 advanced humanization and authentic independent performance variations are deferred. No change to stable release or public installer without owner approval.

## Resume policy

Review the branch diff against v2.0.1; start at compilation/testing rather than rewriting the tuning engine. Keep release version untouched until an approved tested release. Do not merge this development branch into main/stable. Verify before claiming functionality beyond the passing pure C++ tests.
