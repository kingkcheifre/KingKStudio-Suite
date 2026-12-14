# KingKStudio Suite V1.0 — Public Beta

**Windows x64 · v1.0.0-beta.1 · Documentation preview**

KingKStudio brings a pattern-based digital audio workstation, a vocal processor, a guitar and bass rig and a drum instrument into one production environment. It is for beginners making their first beat, independent artists recording at home and producers looking for a familiar pattern workflow. Users of FL Studio may recognize the sequence of steps. KingKStudio has its own design and roadmap and no affiliation with Image-Line.

The creator guided the musical requirements, visual identity and testing through AI-assisted programming, also known as vibe coding. The goal is an accessible open-source suite. Source licensing and redistribution clearance are pending.

> **Experimental beta.** Expect possible crashes, audio glitches, driver limitations, incomplete features, plug-in incompatibilities, unexpected project behavior, performance issues and visual scaling problems. Save often, keep backups and avoid relying exclusively on this release for critical commercial sessions. Compatibility depends on the host, OS, device, licenses and content. No affiliation with Image-Line, Toontrack, Steven Slate, Focusrite or other referenced manufacturers.



[English tutorial](docs/EN.md) · [Guía en español](docs/ES.md) · [Install / Instalar](docs/INSTALL.md)

## Downloads and installation
Public downloads are on hold. The planned downloads are KingKStudio-Suite-V1.0-Public-Beta.exe, its ZIP and SHA256SUMS.txt. Use the checksum instructions before opening any unsigned installer. Windows x64, administrator access for installation and an audio output are required. A compatible audio interface is useful for recording. MIDI hardware is optional. Leave space for factory content and recordings.

Select English or Spanish in Setup. Choose Complete or select individual components. Use the Start menu to launch the DAW. The application interfaces remain primarily English.

| Product | Version | Standalone | VST3 | First task |
|---|---|---|---|---|
| KingKStudio DAW | 0.9.0 | Yes | Host | Sequence patterns, record, edit clips, route and export |
| KingKVox | 0.5.1 | Yes | Effect | Tune and shape a vocal with dynamics and ambience |
| KingKGuitar | 0.2.1 | Yes | Effect | Tune guitar or bass, arrange pedals and choose an amp |
| KingKDrums | 1.0.4 | Yes | Instrument | Play a kit, edit grooves and split drum outputs |

## Start a session
Select an audio device, open Plugin Manager and use Scan all. Drag KKD to Beat Rack. Place your pattern in Playlist, choose Song and press Space. Record a vocal on a separate mixer insert and add KingKVox. The [first-song tutorial](docs/EN.md#make-eight-bars) covers the Piano Roll, routing, EQ, Clip Editor and export.



### Bring your own sounds
- [Guitar and bass](docs/EN.md#kingkguitar--insert-effect) — Load NAM accepts compatible mono models through the integrated engine. Use Load WAV IR for a cabinet. Bypass additional cabinet processing on a full-rig capture. No personal captures or commercial IRs ship with the suite.
- [Drum libraries](docs/EN.md#kingkdrums--instrument) — import authorized WAV folders, ZIPs or the documented SFZ subset. Review velocity and round-robin assignments. MIDI profiles translate notes. They do not decode EZX, SDX or SSD containers.
- [Vocal effects](docs/EN.md#kingkvox--insert-effect) — try the clean, rap, melodic, heavy and ambient starting points. Pitch and time processing may introduce artifacts.
- External plug-ins must be obtained and installed separately. No AU or AAX build. Both editions use the same core and preserve references to existing locally licensed libraries.

## Testing and feedback

The Windows x64 candidate passed isolated setup, project recall, audio export and VST3 hosting checks. Focusrite USB ASIO was detected but failed to open during our latest test. Windows Audio opened successfully. Physical recording and a full session with all four applications remain unverified.

[Report a reproducible issue](CONTRIBUTING.md) · [Community standards](CODE_OF_CONDUCT.md) · [Roadmap](ROADMAP.md)

Thanks to the JUCE, NAM, TinySoundFont, FluidR3 and drum-library contributors.
