# KingKDrums 1.0.9 | KingKStudio Suite

Close all hosts before upgrading. This uses the existing KingKDrums identity and standard Windows installation paths. Back up projects before saving in this revision. User kits and library preferences live outside the installation. Standalone Options selects audio and MIDI devices. VST3 uses host devices.

## Groove editor

The first 36 menu entries are new two-bar performances and one-bar fills. The 120 previous patterns retain their project indices. Search by style, section, BPM, time signature or intensity. Use the arrows or hover over the selector and turn the wheel. Auto starts local playback when choosing a groove. Follow DAW uses the host clock. The listed BPM is the suggested local tempo.

Paint sixteenths by dragging, right-drag to clear and drag the velocity strip for the selected drum. The ruler sets a loop. Full loop clears the selection. Browse lanes and time with the buttons. Copy and Paste transfer whole patterns. Undo and Redo are scoped to the active pattern. Feel previews the saved settings. Bake writes the transformed notes, then turns Feel off. The grid retains the source positions while previewing timing. Changes to seed and the feel controls are shared across expressive grooves. The seed, pad map, loop and edited patterns are saved with the kit or session. Export MIDI and Drag MIDI use performed notes and the active map. + Part appends a section to song playback.

## Performance

Use Keys in the mixer header. Letters ZXCVBNM and QWERTYUIOP and numeric keypad 0-9, decimal and Enter are individually assignable in Settings. JUCE also reports main Enter as Return. Choose a key, then a drum and use Strike to audition it. MIDI Learn associates the next MIDI note with that articulation. Select one of the four velocity presets. Rec overdubs into the current pattern. Without playback, timing starts at arm. Drum samples ring as one-shots. Closed hats choke open hats, and the prior MIDI choke mappings remain available.

Switching modified kits offers a recovery copy before loading another. In KKS the focused plug-in handles its own shortcuts when permitted. Close the plug-in editor or save after remapping so the DAW can read the updated assignments. KKS Keys targets the selected instrument. With local KKD Keys off the DAW letter layout stays chromatic. Other hosts may reserve keys.

## Samples
Use + Folder to remember a local or external library. Choose Local folders to navigate. Click an audio file to listen, double-click to replace the selected piece or drag to its image. Hold Shift at drop to layer. Star marks a selected file. Save kit stores links and settings. Portable export copies the referenced samples into a fresh folder. Keep drives mounted. Missing files retains the references. Relink searches a folder recursively and accepts only unique matching filenames. Save a new copy after checking replacements.

Import scans a folder, ZIP or SFZ. Review each row, select its piece and microphone and edit low/high velocity and RR order. Double-click to listen. Skip ambiguous entries or assign them manually. Import replaces matching piece/mic zones. Layer adds an alternate set controlled by Layer. Unmapped factory pieces stay available. The importer also saves a snapshot under Imported Kits. Original archives stay intact. ZIP extraction creates a new Imports subfolder in the user library. Use trusted archives and licensed content only. Large library scans and decoding run synchronously. Stop playback before bulk work.

WAV, FLAC, Ogg Vorbis and AIFF are supported through JUCE for hits up to 30 seconds at 8 to 192 kHz. Directory scan limit 4096 hits. ZIP limit 8192 entries, 256 MiB per file and 2 GiB expanded content. An import batch is limited to 100 million decoded stereo frames. Velocity tags Vel, V, Layer and Velocity are ranked into equal ranges across 1-127. RR, Take and Alt numbers set alternate order. Plain variants alternate within matching ranges. No flattening. Use the mic column to match ambient takes with pieces.

SFZ subset supports group and region, integer key or lokey mapped through the active note map, lovel, hivel, seq_position ordering and relative sample paths beneath the SFZ directory. No includes, scripts, key ranges, tuning opcodes, loops or encrypted containers. Superior 3 and EZdrummer 3 are partial MIDI profiles. SSD5 / GM core is a starting map for GM-configured Slate setups. Use MIDI Learn or CSV to match the exact preset. No EZX, SDX or SSD library decoding or activation bypass. Use a licensed original plug-in in the host or authorized readable sample exports.
https://support.stevenslatedrums.com/hc/en-us/articles/360033680013-MIDI-Learn-and-Mapping-in-SSD5-5

## Console
Drag the dividers to resize the library and lower console. Use Mixer to collapse it. Click a strip to edit, drag pan or gain and use M or S. Double-click the inspector name to rename. Low and Air are independent EQ controls. In and End are source percentages. + Bus creates up to eight subgroups. Assign source strips to groups with the inspector selector. Percussion is one sample-only slot using GM percussion notes such as 56. The central Kit page controls individual articulation tuning and envelopes for the original 20 slots.

Stereo folds everything to Master. Multi out uses twelve additional stereo pairs when activated by the host. Kick, snare, toms, hats, crashes, room, overheads, ride, China/splash, percussion and groups A/B are pairs 1 to 12 after Master. Unavailable destinations fall back to Master. When a cymbal lacks a direct recording its overhead take supplies its own routed output once. A single active direct bus with no configured mic destinations includes those mics. In KKS use Split KKD to Mixer. Already split projects retain their previous layout. Verify balances before exporting.
