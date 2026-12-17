# KingKStudio Suite v2.0.0 — production verification

## Final Windows x64 results

- Clean Release build of the DAW from the staged corresponding source and included dependencies. Unchanged plug-ins reused. All 11 staged application, helper and VST3 binaries matched the clean installation by SHA-256.
- 27/27 Playlist and Beat Rack checks passed, including source retention across tools, both painting directions, skipped cells, snapping, stroke undo/redo, routing, sample selection, hosted instrument assignment, four audio and pattern chop styles, fades, rendered WAV levels and project recall. Clicking the drop row in the installed desktop application opened Add Instrument.
- 13/13 simulated device lifecycle checks passed, including hosted CrownBass mixer output, configuration changes and stalled callback recovery. Recording panel checks passed 7/7 with synthetic input. All five suite editor views fit the test workspace without scrollbars.
- Clean isolated installation and isolated uninstall exited successfully. The uninstaller removed the test application and retained a user-created test file. This disposable test omitted registration and shortcuts.
- A restricted Low Integrity setup attempt failed with Windows error 5 on the current-user uninstall key. The identical unsigned installer completed over the existing production installation in the regular Windows session. Programs and Features displayed version 2.0.0. Desktop and Start menu shortcuts were present, the desktop target matched the tested executable and that target launched successfully. No security settings or permissions were changed.
- Release staging checks covered source and installed payload identifiers, credential patterns, factory media and notices. No private NAM models, personal IR banks or imported kits were selected for packaging. Gallery captures came from the installed production application, including its isolated demonstration session.

No physical ASIO switching, MIDI controller test, subjective listening, exhaustive personal-data comparison or clean rebuild of unchanged third-party components was performed. See LIMITATIONS.md for imported drum kit issues. The following earlier results describe prior builds only.
# KingKStudio Suite 2.0.0 • Local release verification

Based on Crown Review 4 (aa82527). No public actions. Local Windows x64 installation in an empty test folder with shortcuts and uninstall registration suppressed. Previous installations were left in place.

## Results

- Rebuilt the DAW and its Windows resource with the existing Ninja cache. Reused existing plug-ins, helper and factory assets.
- Recording panel, 7/7. The running DAW invoked the panel and toolbar callbacks, reclaimed 242 logical pixels and restored both saved panel states. Synthetic input B was recorded to a 24-bit WAV. The same take contained 768 frames with expected values in each of three 256-frame blocks spanning collapse and expansion. Selection, physical input index, monitoring and armed mixer destination stayed unchanged. This was a programmatic UI check, not a physical mouse or microphone test.
- Inno Setup exited 0. Four installed application binaries and six VST3 modules matched staging by SHA-256. Factory data included 349 WAV files, 360 FLAC files, 22 MIDI files, a SoundFont and the Kars DLL.
- Installed device-flow check, 13/13. Real CrownBass VST3 through the mixer, simulated duplex drivers and mic, sparse output handling, reversion, failed and stalled changes, timeline playback, 44.1/48/96 kHz and blocks of 128/192/512/1024 samples. The installed DAW also started without test arguments under an isolated profile, exposed a responding main window and exited after a close request.
- Reused prior Crown Review 3 results for unchanged areas. Its earlier test, suite-host, rc3-check and crown-flow runs passed 87, 35, 32 and 15 checks respectively. These are historical results.
- Source staged from the v1.1.0 public source archive with Crown product sources, corresponding Windows build materials, notices, fonts and content. Local quoted include paths checked. No personal library folders used. Prior third-party notices retained, with CC0 string-bank attributions added.

## Before publication

Owner approval remains required. A clean build of the repackaged source, real Focusrite switching, listening, physical MIDI, production shortcut creation, uninstall and an in-place upgrade were not tested in this pass. The installer is unsigned. See LIMITATIONS.md for imported drum kit issues and other limitations. No online updater or public release was enabled.

## Final Playlist verification • based on e04ec26

Rebuilt only the DAW with the existing cache. The earlier checks above are from the pre-Playlist production pass. This final installer was installed into a separate empty Suite2 folder with registration and shortcuts disabled. Setup exited successfully and ten staged EXE/VST3 binaries matched the installed versions.

The installed DAW passed 17/17 checks using --playlist-pass in an isolated profile. Tests invoked Playlist handlers with synthesized mouse events, a generated recording and MIDI notes. Audio Paint retained the route, offset, shared sample data and fades. Reversing the drag did not duplicate placements. Undo and redo acted on the complete stroke. The pattern brush still placed multiple clips.

The test adjusted and reset both handles, then measured the exported stereo WAV at the fade midpoints and plateau. Levels matched 0.125, 0.25 and 0.125 within 0.001. All four Chop styles passed full left-channel sample comparison against uncut synthetic WAV exports with tremolo and a fade, alternating forward and reverse playback, tolerance 0.00001. MIDI scheduler checks retained the sustained note and later attack across all four styles. The project round trip retained slice phase, fade and routing.

These checks did not include manual menu interaction, critical listening, physical inputs or every combination of third-party insert effects. Audio Chop is limited to 512 pieces per operation. For narrow clips, zoom in to access handles. Prior limitations remain.

