## 1.1.0 • New device preferences, adjustable metronome, drag erase, Piano Roll randomization and arpeggiation, MIDI drop, cabinet library and Expand Your Studio.

# v1.0.0-beta.1 • candidate
First combined installer. DAW 0.9.0 includes Plugin Manager and drum integration. Vox 0.5.1 and Guitar 0.2.1 retain their existing processors and identities. Drums 1.0.4 includes editable seeded grooves, keyboard pads, reviewed kit import and multi-output routing. New English and Spanish guides. No new audio processing or preset migration in this packaging revision.

# KingKStudio Suite v1.0.1 Public Beta — Playlist Workflow Update

This maintenance update improves arrangement editing and navigation following hands-on testing of the initial public beta.

- Improved automatic pattern and audio clip selection for subsequent playlist placement.
- Added distinct mouse cursors for playlist editing modes.
- Added mouse-wheel arrangement zoom.
- Added horizontal and vertical playlist navigation scrollbars.
- Preserved existing recording, mixing, plugin hosting and export functionality.

The Windows installer is unsigned. An Avast CyberCapture conflict was observed during installation. If installation is interrupted, keep antivirus protection enabled, allow analysis to finish and verify the download against SHA256SUMS.txt. If it remains blocked, report the detection to Avast and the project. Do not bypass a security warning.


# KingKStudio Suite v1.0.2 Public Beta — Creative Workflow & Content Expansion

## What's New

- 216 original DAW samples. The 200 existing sounds are joined by 16 synthesized risers, toms, subs and bells. See Notices/SampleManifest.json for hashes, sources and AGPL-3.0-only terms.
- Single-click audition with Auto, preview volume and Stop. Double-click auditions even with Auto off. Search runs in the background. Drag the floating sample badge to the Playlist or Beat Rack. Drop on a sample channel name to replace its sound or elsewhere in the rack to add a channel. Escape cancels.
- Optional mda JX10 synth and mda Limiter effect, built together from MIT-licensed VST3 SDK sources. Select the extras component if you do not have mda installed. Use the official Microsoft Visual C++ x64 runtime if required. In Plugin Manager scan the common VST3 folder including KingKStudio Extras. No other new external plug-ins are included.
- Plugin Manager adds NEW, Mark reviewed, category and folder filters, details, file location and double-click insertion. Select a destination first.
- Export Audio offers WAV PCM 16/24, float 32 or OGG Vorbis, 44.1/48/88.2/96 kHz, mono or stereo, mix and optional stems, normalization, metadata, three-second tail and start/end in seconds. Leave the end blank for the whole song. Each job creates a new destination subfolder. Peak is measured before encoding. Normalization uses temporary disk space and targets approximately -0.1 dBFS per file.
- The DAW splash stays visible one extra second.

## Known limitations

Preview is limited to the first 30 seconds. Background search is limited to 5,000 matches and eight subfolder levels. Folder expansion and loading a dropped sample can still take time on slow disks. No MP3 encoder is bundled. OGG does not write copyright. WAV uses RIFF INFO. Metadata display depends on the player. The mda effects and instrument use host parameter controls. Existing mda installations in custom directories may share IDs, so deselect extras if already installed. No third-party vocals or commercial packs. Physical recording, Focusrite ASIO and an administrator upgrade on a live system require local testing.

Unsigned Windows installer. Avast CyberCapture has interrupted installation. Keep protection enabled, allow analysis to finish, verify SHA256SUMS.txt and report persistent blocks to Avast and the project. Do not bypass warnings. Back up projects, plug-ins and presets before upgrading. Previous releases remain available.

