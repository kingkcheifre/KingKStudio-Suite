# Your first song in KingKStudio
**Experimental Windows beta.** Save frequently and keep independent backups. Crashes, dropouts, driver and plug-in incompatibility, scaling faults, unfinished features and unexpected recall are possible. Keep critical work on a proven setup. No affiliation with Image-Line, Focusrite, Toontrack or Steven Slate. Read [Installation](INSTALL.md) first.

## Connect and listen
A DAW is a recorder, sequencer and mixer. An instrument makes sound from notes. An effect processes incoming sound. A standalone program owns its audio device. Inside a host, use the host's device settings.
1. Start with speakers low and headphones on. Connect a mic to a mic input or a guitar to an instrument input with INST selected. Choose Audio Setup. For a Scarlett, choose native Focusrite USB ASIO when installed, the actual input carrying the signal and the stereo output feeding the headphones. Windows Audio is an alternative.
2. Start at 48 kHz and 256 samples. Rate is samples per second. A smaller buffer reduces delay but may cause clicks. Increase it for dropouts. Match the interface rate. Enable your MIDI controller for note input.
3. Choose the input on a mixer channel, arm it for recording and enable monitoring to hear it. Avoid monitoring simultaneously through interface and software. Keep microphones away from speakers. Reduce input gain before peaks reach red.

## Find a plug-in
Open Plugin Manager. Use + Folder for an additional VST3 location, Scan folder or Scan all. After an update use Rescan selected. New only skips known entries. Search by name, edit category and tags, save and mark Favorite. Disable failing entries, verify architecture and reinstall missing plug-ins from their vendor before rescanning. A scan does not install or update anything. Drag instruments to Beat Rack and effects to a mixer insert. Save a project copy before replacing an unavailable plug-in.

## Make eight bars
1. New opens an empty Playlist. Set BPM to 100 and choose 4/4 via the time signature. Four beats make one bar.
2. In Beat Rack choose a starter kit or load KingKDrums. For separate starter rows click kicks on steps 1 and 9, snares on 5 and 13 and hats on alternating steps. For KKD use different MIDI pitches in Piano Roll. Play in Pattern mode. Space starts or stops. Pause holds your place.
3. Choose a new pattern. Add a factory piano. Enable typing piano, select the piano and play Z X C. In Piano Roll draw C, E and G together for a chord. Drag note ends to adjust length. Try a USB MIDI keyboard with recording armed.
4. Select the drum pattern and place copies across eight bars of the Playlist. Place the piano on another lane. Choose Song to hear both. A lane controls **when** a clip plays. The numbered mixer assignment controls **where its sound goes**. Moving a clip between lanes does not change its effects.
5. Assign drums to insert 1 and piano to 2. Select each strip, adjust volume and pan, and drag the integrated EQ points to shape frequencies. Use a bus for a shared group and sends for parallel effects. Avoid sending a group back into itself.
6. Arm another input, monitor and record a vocal or guitar pass. Stop and double-click the waveform. In Audio Clip Editor set the destination number, reduce gain, center pan and add short fades. Use preview, waveform zoom and scroll to locate edits. Start and End Cut trim playback. Speed, pitch and stretch can introduce artifacts. Bypass to compare. The source recording stays separate.
7. Insert a vocal or guitar effect on the assigned channel. Balance against the drums with headroom at Master. Try themes in settings. Save as a new project in its own folder. Reopen it and play a section before exporting Song to WAV. Export stems for separate tracks and check the files individually.

## KingKVox • insert effect
For singers, rappers and aggressive vocals, open a vocal insert, select KingKVox and start with a preset. Watch input, output and gain reduction. Compare bypass at equal loudness. Drag modules to change order, leaving the limiter last.
- Clean singing — gentle gate, high-pass rumble, small EQ cuts, light compression and a short room.
- Rap or R&B — reduce sharp S sounds with de-essing, add subtle saturation and a quiet tempo delay.
- Melodic — set the song key and scale before enabling pitch correction. Start slow with formants preserved. Faster speed makes tuning more obvious. Test exposed notes.
- Metalcore — ease the gate to protect tails, control peaks and blend colour or doubling. This processor cannot substitute for safe vocal or microphone technique.
- Ambient — try chorus, a long reverb and filtered repeats. Lower the wet mix until words remain clear.

## KingKGuitar • insert effect
Connect guitar or bass as above. Use the tuner, set input trim below clipping and choose an amp. The software voices are Warden 6505, Dual Wrecktifier, Fang 5150 III, Fried-Man EB-100, Kingsman CJM800, Tangerine Rockverb, Petrol VH4, SLO Jam-100, Bender Twin Reverb, Dolan JC-120, Pegam SVT and Vøx Crown 30. Names do not guarantee a particular hardware capture. Without a matching file expect algorithmic processing. Drag pedals into the signal path or reorder them. Click a switch to bypass.
- Metal rhythm — gate, low-drive boost, high gain and a tight cabinet. Increase gain only until palm mutes start to blur, then back off.
- Metalcore lead — mid boost, delay and a short plate-like reverb. Clean ambient — clean amp, chorus and long reverb. Classic rock — moderate crunch and mild overdrive. Bass — compression into Pegam with bass cabinet and gentle EQ.
- NAM files model equipment response with neural networks. Obtain a compatible mono model from its creator, read its license and download the .nam file. Click **Load NAM**, select the file, check the loaded name and adjust input. No separate NAM plug-in is needed. A pedal capture may still need an amp stage. An amp-only capture usually needs a cabinet. For a full rig already containing a speaker bypass the extra cabinet before auditioning. Automatic identification is not guaranteed.
- A cabinet impulse response captures the linear speaker and microphone colour. Check the license even for free files. Open Cabinet / Custom IR, choose a local factory entry if available or **Load WAV IR**, select a WAV and adjust Cabinet level. Start with mono or stereo PCM WAV at 44.1 or 48 kHz. The convolution engine handles rate conversion. Other formats and rates need validation. Use Parallel Rig B for a second path and blend with Parallel. Save As a .kkg preset. If a linked IR moves, select the WAV again and resave. No external cabinets or captures are supplied.

## KingKDrums • instrument
Launch standalone for mouse or MIDI play or load the VST3 in Beat Rack. Audition the acoustic kit, browse a folder or external drive, preview a sample and drag to a piece. Save a new kit before replacing or layering. For an electronic kit use your own readable samples.
1. Choose a trusted folder, ZIP or SFZ. Example organization

    My Drum Kit/
      Kick/Velocity 01/Kick_Vel01_RR01.wav
      Kick/Velocity 02/Kick_Vel02_RR01.wav
      Snare/Center/   Snare/Rimshot/   Snare/Sidestick/
      Toms/Rack/   Toms/Floor/
      HiHat/Closed/   HiHat/Open/   HiHat/Pedal/
      Cymbals/Crash/   Cymbals/Ride/
      Room/   Overheads/

2. Review inferred names, mic, articulation, velocity 1–127 and round-robin order. Audition rows and correct ambiguous assignments before import. Velocity selects playing intensity. Round robin alternates variations. Try CC4 for hat openness and choke an open hat with a closed hit. Save kit and retain source files.
3. Use Mapping or MIDI Learn to adapt notes. The SFZ subset reads group, region, integer key or lokey, lovel, hivel, seq_position and relative samples. Partial Superior 3, EZdrummer 3 and SSD5/GM maps translate notes only. Protected EZX, SDX and SSD containers cannot be imported. Host the licensed original instrument or use permitted WAV exports.
4. In Grooves select a style and audition with arrows. Edit hits, import or export MIDI and adjust humanization. Keep the seed for repeatable playback. Change it for another performance. Assign keyboard or numeric pads, select the kit and record a fill. Host shortcuts and physical key rollover can limit input.
5. Open the lower mixer. Adjust individual tuning and envelopes, strip EQ, pan, mute and faders. Stereo folds the kit together. For separate outputs choose multi-output, then **Split KKD to Mixer** in KKS. Solo kick, snare and room returns to check routing. Use insert effects and export the song or stems. Other hosts must enable the extra pairs.

## Keep projects portable
Save updates with Save and milestones with Save as. Copy linked recordings, samples, presets, IRs and models with the project where permitted. A project alone is not a guaranteed portable archive. Restore missing files at their original location, use kit relink or reselect moved media and save a copy. Recover from a dated backup if a project fails. KKD MIDI export contains events, not audio.

## Other Windows hosts
Install VST3 and rescan. In FL Studio use Manage plugins. In Live use Plug-Ins preferences. Cubase offers VST Plug-in Manager. REAPER uses Preferences > VST. In Studio One use Locations > VST Plug-Ins. In Bitwig use Locations. In Mixcraft use plug-in preferences. In VST3-capable Reason versions use the plug-in manager. Names vary by version. Add KKD to an instrument track and KKG or KKV to an audio insert. These are orientation tips, not host certifications. No AU or AAX build is included.

## Licensing
Original software is AGPL-3.0-only. The KingKStudio name and logo are reserved separately. See Notices/TRADEMARKS.md and Notices/COPYRIGHT.md in the installed suite.


## Playlist v1.0.1
In Select, click a pattern or audio clip and then click an empty lane position to place another instance. Drag an existing clip to move it. Drag its right edge to adjust its length. Turn the wheel over the timeline to zoom around the pointer. Use the bottom and right scrollbars to navigate.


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
