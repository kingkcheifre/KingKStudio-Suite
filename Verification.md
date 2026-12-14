# Suite 1.0 • v1.0.0-beta.1 • 14 December 2026
**Windows beta.** Tests cover release components and a redirected setup using the same payload. They do not certify production installation or audio hardware.

## Inputs
Private default branches checked for DAW 0.9.0, KKD 1.0.4, KKG 0.2.1 and KKV 0.5.1. Guitar and vocal source ZIP Git blob IDs matched. DAW and Drums use the source packages verified against their latest release trees. No previous Git history imported. The public guitar components and checks were recompiled with original procedural artwork. The other three products use their component release binaries. All four staged source projects passed CMake configuration and generation with local JUCE, NAM and ASIO dependencies. A fresh end-to-end compile from the source ZIP and binary reproducibility are outstanding.

## Installer tests
- Inno Setup produced both edition EXEs. Only the redirected Public test build was executed. That build omits machine registration and shortcuts and redirects shared destinations. It uses the production components and file list.
- English full setup and Spanish standalone Vox plus guides passed. Automated interaction captured language, component and completion screens. Spanish screens also captured. Documentation-only setup exercised in both languages.
- All four installed app hashes and three VST3 modules with metadata matched staging. Verified 200 WAVs, 360 FLACs, drum manifest, FluidR3 GM and three Markdown guides byte for byte.
- Simulated upgrade used an older KKD module in the standard relative path and a user WAV. An uninstall retained the preexisting module at the updated version and user WAV. Separate custom uninstall removed Vox and kept a preset marker. No test against live individual-product registry entries, real prior uninstallers, custom VST3 paths, shortcuts or machine-wide upgrade. Back up shared modules before installation. Older standalone programs can coexist.
- No migration is attempted. Existing settings and personal libraries are referenced at their original locations. A disconnected drive or custom location can require manual relinking. No duplicate scan across arbitrary third-party directories.

## Automated processing
- Installed DAW core 86 PASS, workspace 183 PASS on the same release binary, isolated suite host 28 PASS. Zero failures in these three checks. DAW checks cover synthetic recording and recall, sample playback, mixer and WAV/stem rendering at 44.1, 48 and 96 kHz. Workspace exercised instruments, EQ, clip editor, plugin discovery and insert drops.
- Installed modules were copied into the isolated host fixture with bank staged beside KKD. Hosted Vox and Guitar effects processed signals. Drums returned distinct scheduled audio on nine pairs. Repeated mix, kick and drum bus exports had identical PCM. This does not validate discovery under real machine paths.
- KKD tests ended with zero failures including mapping, import and deterministic grooves. Guitar checks first reported a missing fixture. With the upstream LSTM test model supplied, the new standalone harness reported zero failures including local model and cabinet checks. No private test fixtures are distributed. Tuner harness ran. The initial Vox command mistakenly received a model file in the WAV argument. Corrected with a synthetic 224 Hz harmonic WAV and completed with zero failures. No claim of human vocal audition.
- Focusrite appeared in enumeration. The installed DAW opened Windows Audio at 44100 Hz, 441 frames, monitoring off. **Focusrite USB ASIO failed to open with 0x5.** The same error appears in earlier tests. Cause unconfirmed. No driver changes.

## Open checks
Actual instrument and microphone recording, human listening, physical MIDI, a combined four-product production session, all external host combinations, all historic regression suites, fresh pluginval, manual NAM and cabinet file-picker workflows and a full privileged install and uninstall remain unverified. Do not use these results as a claim that all acceptance checks passed.

## Publication review
The gallery includes real regression screenshots and installer probe images. Path-bearing captures were omitted. Missing or incomplete views include Plugin Manager, recording and audio settings, Audio Clip Editor, dedicated routing, preset lists, pedal and NAM selection, and kit import. No mockups substituted.

## Distribution audit
The updated redirected installer matched the bundled software license, trademark policy, copyright scope, three user guides, SoundFont, 200 original WAVs and 361 drum bank files. Files in the private Personal package were not added. Full software license and notices are in the installer.
Each of 360 drum hashes matched the manifest. Source breakdown by credited collection is 234 MuldjordKit, 72 DRSKit, 30 Naked Drums, 12 Frankensnare and 12 Big Rusty Drums. See KKD/notices. The 21 font hashes match the guitar notice, with identical shared fonts across products. Kit and microphone artwork matched the original AI output files byte for byte, with embedded OpenAI provenance tags. This is a provenance check, not a legal guarantee of originality.
All 14 legacy guitar JPEGs were excluded. No personal NAM capture, IR library or recording is included. The release tree and staged binaries were checked for known local usernames, private paths, key markers and excluded file types. The source contains public GitHub URLs, a generic JUCE path example, and compatibility lookup names. An automated scan cannot guarantee detection of every secret or third-party claim.
The source ZIP includes JUCE 8.0.6 modules and build support, NAM sources and headers, GPLv3 ASIO headers and applicable notices. The unneeded AAX SDK and separate proprietary license PDFs are excluded. This audit records project evidence, not legal advice.


## v1.0.1-beta.1 • Playlist Workflow Update
Automated Windows x64 tests. 206 workspace checks passed, including pattern-to-pattern, pattern-to-audio and audio-to-pattern placement, independent mixer route and rack identity, save/reopen, undo/redo, edge trim and move without duplication, eight tool cursors, cursor-anchored zoom and both scrollbar drags. These use synthetic mouse events in a running window. The populated Playlist was visually inspected.
The redirected English v1.0 installer was upgraded with the Spanish v1.0.1 test installer in the same directory. All six user markers survived. Application, VST3, factory WAV, SoundFont and drum bank files matched. Installed core and suite host regressions passed, including simulated recording and playback, project recall, mixer routing and WAV/stem exports. Plugin binaries match the original public release. No live ASIO recording or privileged system upgrade was performed. The earlier beta limitations remain applicable.
The Windows installer is unsigned. An Avast CyberCapture conflict was observed during installation. If installation is interrupted, keep antivirus protection enabled, allow analysis to finish and verify the download against SHA256SUMS.txt. If it remains blocked, report the detection to Avast and the project. Do not bypass a security warning.
