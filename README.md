# KingKStudio Suite V1.0.2 — Public Beta

**Windows x64 · v1.0.2-beta.1**

KingKStudio brings a pattern-based digital audio workstation, a vocal processor, a guitar and bass rig and a drum instrument into one production environment. It is for beginners making their first beat, independent artists recording at home and producers looking for a familiar pattern workflow. Users of FL Studio may recognize the sequence of steps. KingKStudio has its own design and roadmap and no affiliation with Image-Line.

The creator guided the musical requirements, visual identity and testing through AI-assisted programming, also known as vibe coding. The original software is open source under [AGPL-3.0-only](LICENSE). The [KingKStudio name and logo](TRADEMARKS.md) are reserved separately. See [copyright and scope](COPYRIGHT.md).

> **Experimental beta.** Expect possible crashes, audio glitches, driver limitations, incomplete features, plug-in incompatibilities, unexpected project behavior, performance issues and visual scaling problems. Save often, keep backups and avoid relying exclusively on this release for critical commercial sessions. Compatibility depends on the host, OS, device, licenses and content. No affiliation with Image-Line, Toontrack, Steven Slate, Focusrite or other referenced manufacturers.

![KingKStudio workspace](docs/images/Default-1920.png)

[English tutorial](docs/EN.md) · [Guía en español](docs/ES.md) · [Install / Instalar](docs/INSTALL.md) · [Gallery](GALLERY.md) · [Release notes](RELEASE.md)

## Downloads and installation
Use the [GitHub release page](https://github.com/kingkcheifre/KingKStudio-Suite/releases/tag/v1.0.2-beta.1) for the public EXE, ZIP, full matching source and SHA256SUMS.txt and choose **KingKStudio-Suite-V1.0.2-Source.zip** for the complete build. GitHub’s automatic snapshots omit large dependencies and content. Use the checksum instructions before opening any unsigned installer. Windows x64, administrator access for installation and an audio output are required. A compatible audio interface is useful for recording. MIDI hardware is optional. Leave space for factory content and recordings.

Select English or Spanish in Setup. Choose Complete or select individual components. Use the Start menu to launch the DAW. The application interfaces remain primarily English.

| Product | Version | Standalone | VST3 | First task |
|---|---|---|---|---|
| KingKStudio DAW | 0.9.2 | Yes | Host | Sequence patterns, record, edit clips, route and export |
| KingKVox | 0.5.1 | Yes | Effect | Tune and shape a vocal with dynamics and ambience |
| KingKGuitar | 0.2.1 | Yes | Effect | Tune guitar or bass, arrange pedals and choose an amp |
| KingKDrums | 1.0.4 | Yes | Instrument | Play a kit, edit grooves and split drum outputs |

## Start a session
Select an audio device, open Plugin Manager and use Scan all. Drag KKD to Beat Rack. Place your pattern in Playlist, choose Song and press Space. Record a vocal on a separate mixer insert and add KingKVox. The [first-song tutorial](docs/EN.md#make-eight-bars) covers the Piano Roll, routing, EQ, Clip Editor and export.

![Drum groove editor](docs/images/Groove05.png)

### Bring your own sounds
- [Guitar and bass](docs/EN.md#kingkguitar--insert-effect) — Load NAM accepts compatible mono models through the integrated engine. Use Load WAV IR for a cabinet. Bypass additional cabinet processing on a full-rig capture. No personal captures or commercial IRs ship with the suite.
- [Drum libraries](docs/EN.md#kingkdrums--instrument) — import authorized WAV folders, ZIPs or the documented SFZ subset. Review velocity and round-robin assignments. MIDI profiles translate notes. They do not decode EZX, SDX or SSD containers.
- [Vocal effects](docs/EN.md#kingkvox--insert-effect) — try the clean, rap, melodic, heavy and ambient starting points. Pitch and time processing may introduce artifacts.
- External plug-ins must be obtained and installed separately. No AU or AAX build. Preserve the original locations of linked media and locally licensed libraries.

## Development and credits
Read [Build](BUILD.md), [software license](LICENSE), [dependencies and credits](THIRD-PARTY-NOTICES.md), [sample terms](DAW/Sample-Licensing.txt), [drum recording credits](KKD/notices/Attribution.txt) and [verification](Verification.md). Thanks to the JUCE, NAM, TinySoundFont, FluidR3 and drum-library contributors.

[Report a reproducible issue](CONTRIBUTING.md) with versions, audio settings and minimal steps. Omit private media and personal paths. [Security](SECURITY.md) · [Community standards](CODE_OF_CONDUCT.md) · [Roadmap](ROADMAP.md) · [Changes](CHANGELOG.md)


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
