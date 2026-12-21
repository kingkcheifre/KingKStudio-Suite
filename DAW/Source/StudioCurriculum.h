inline static constexpr const char* curriculum[] = {
R"KKS(#Getting Started
Welcome to KingKStudio|Open a project > Choose a view > Make a sound|Start with a blank project or open a song you already have. Try a Beat Rack pattern to hear a result before building an arrangement.
The DAW interface|Beat Rack > Playlist > Mixer|The Beat Rack holds instruments and steps, and the Piano Roll edits notes. The Playlist lays out the song, while the Mixer controls how tracks sound together.
Menus and windows|Menu > View > Editor|Use View to open the Playlist, Beat Rack, Piano Roll, Mixer or browser. A view changes what you see while your song stays open.
Transport and tempo|Play > Pause > Stop|Use Play to hear the song and Stop to return to the playback start. Tempo is measured in beats per minute and sets the pace of the grid.
Creating and saving projects|New Project > Save As > Open Recent|Start from File → New Project and save a named copy before recording. Open Recent helps you return to a project you worked on before.
Keyboard shortcuts|F5 Playlist > F7 Piano Roll > F9 Mixer|Space starts or stops playback. F6 opens the Beat Rack, and the Help menu lists the main shortcuts.

)KKS",
R"KKS(#Audio & Device Setup
Audio interfaces|Microphone > Interface > Computer|An audio interface converts your input signal into digital audio and sends playback to your headphones or speakers. Connect one before selecting it in Audio setup.
Manufacturer drivers|Interface model > Manufacturer support > Device list|On Windows, check the manufacturer’s support page for the driver for your exact interface model. Follow its instructions, then reopen Audio setup and check that the device appears.
Audio devices and ASIO|Audio setup > Driver type > Audio interface|Open Options → Audio setup and choose the driver type and device available on your system. If your manufacturer supplies an ASIO driver, select its matching device to access the interface inputs and outputs.
Inputs and outputs|Input 1 > DAW > Outputs 1–2|An input brings audio into the DAW, and an output carries playback to your interface. Use the device settings to enable the channels you need and route monitoring to the outputs you actually use.
Sample rates and buffers|Sample rate > Audio blocks > Playback|Sample rate is the number of samples taken per second. The buffer is a block the computer processes at once, so smaller blocks reduce delay and leave less time to finish each block.
Latency and dropouts|Smaller buffer > More CPU headroom needed > Listen|If playback crackles, first check whether a demanding project or plugin is overloading the audio processing. Raising the buffer can help when mixing, while recording usually benefits from a lower stable setting.
Direct and software monitoring|Input > Direct or DAW > Headphones|Direct monitoring plays the interface input through its own monitor path. Software monitoring lets you hear DAW effects, and hearing both paths together can sound doubled.

)KKS",
R"KKS(#Understanding Your Equipment
XLR microphone cables|Microphone > Three-pin XLR > Interface|A standard XLR microphone cable usually carries a balanced microphone signal. Connect it to the microphone input rather than a headphone or instrument jack.
Quarter-inch TS and TRS|TS: tip and sleeve > TRS: tip, ring and sleeve|A TS plug typically carries an unbalanced mono instrument signal. A TRS plug can carry balanced mono or stereo, depending on the device and jack.
Mic, instrument and line levels|Microphone > Guitar pickup > Line output|Microphone, passive instrument and line outputs need different input settings. Match the interface input mode to the connected source so the level and tone behave as expected.
Instrument and Hi-Z inputs|Passive pickup > Hi-Z input > DAW|Hi-Z is the high-impedance mode commonly used with passive guitar or bass pickups. Use the interface’s Instrument or Hi-Z setting when appropriate for the source.
48V phantom power|Condenser mic > XLR > 48V supply|Some condenser microphones need phantom power over XLR. Check the microphone and interface manuals first, and turn down monitoring before switching phantom power or reconnecting equipment.
Headphones and monitors|Headphone jack > Interface > Monitor outputs|Plug headphones into the headphone output and powered monitors into the appropriate line outputs. Begin with playback volume low and raise it gradually.

)KKS",
R"KKS(#Your First Recording
Guided vocal setup|Right-hand recording guide > Vocal input > Arm|Use the right-hand recording guide to work through the vocal setup. Confirm the chosen input responds when you sing before you start recording.
Manual vocal setup|Microphone > Select input > Record|Choose the connected microphone input and route playback to headphones. Arm the recording destination and check the meter before recording your take.
Selecting the correct input|Physical jack 1 > Input 1 > Meter|The input number corresponds to a physical jack on your interface. Speak or play while watching the input meter to confirm you selected the right source.
Setting safe recording levels|Quiet > Healthy signal > Clipping|Set input gain while performing the loudest part of the take. Leave space below clipping because cutting the track volume later cannot repair an overloaded recording.
Arming and monitoring|Arm > Monitor > Record|Arming tells the DAW where to record. Monitoring lets you hear the input, so use headphones to reduce the chance that playback spills into the microphone.
Recording and listening back|Record > Stop > Play|Record a short take and press Stop. Return to the beginning of the take and listen back for the performance, level and any background noise.
Recording guitar and bass|Guitar or bass > Instrument input > Audio clip|Connect your instrument to an appropriate interface input, often Hi-Z for a passive pickup. Record a clean take and audition KingKGuitar or KingKBass as a mixer effect.

)KKS",
R"KKS(#The Beat Map
Beat Map and Beat Rack|Sound row > Step grid > Pattern|The Beat Rack shows sounds as rows with steps across time. A lit step means that row will trigger at that point in the pattern.
Loading sounds and instruments|Browser > Beat Rack > Audition|Add an instrument from the Plugins browser or bring a sample into the Beat Rack. Select the new row before editing its steps or opening its Piano Roll.
A basic drum pattern|Kick > Snare > Hi-hat|Try a kick on beat one and a snare on beats two and four. Add evenly spaced hi-hats and listen to the pattern before adding more hits.
Steps, beats and tempo|Four subdivisions > One beat > Four beats|A step is a small subdivision on the grid. In a typical 4/4 bar, sixteen sixteenth-note steps fit across four beats.
Creating and switching patterns|Pattern picker > New pattern > Select|Use the pattern picker to start another musical idea. Switch back to the first pattern to continue working on it independently.
Placing a pattern|Select pattern > Playlist lane > Place|Select the pattern you want to use, then place it on a Playlist lane. Repeat the clip where the same rhythm should play again.

)KKS",
R"KKS(#The Piano Roll
The note editor|Pitch rows > Time ruler > Velocity lane|Pitch goes up and down, and time runs left to right. The lower velocity lane lets you change how strongly a note is triggered.
Editing notes|Create note > Drag body > Resize edge|Click the grid to add a note with the appropriate editing tool. Drag the body to move it or an edge to change its length, and use the editor’s delete action to remove an unwanted note.
Note length and velocity|Note start > Note duration > Velocity|Length determines how long a note is held. Velocity describes how strongly it was struck and can change loudness or articulation depending on the instrument.
Scrolling and zooming|Ruler wheel > Zoom > Edge scroll|Scroll on the ruler to zoom in time. Hold a note near the editor edge to keep moving into newly revealed measures or pitches.
Quantization and expression|Grid > Quantize start > Edit expression|Quantization moves notes closer to a rhythmic grid. Velocity and instrument-supported expression let you shape how precisely placed notes feel.
Selecting and looping sections|Range start > Highlight > Range end|Drag across the ruler to mark the passage you want to hear. Enable looping to repeat that range while you work.
Exporting MIDI|Select pattern > Export MIDI > MIDI file|Use Export MIDI to save note instructions for the pattern. The exported MIDI does not contain the instrument sound, so export audio if you need the finished tone.

)KKS",
R"KKS(Advanced Piano Roll Tools|@piano|Select notes to transform only those notes, or clear the selection to work on the whole pattern. Open Tools to preview quantize, randomize, arpeggiate, legato or chop. Apply keeps the preview as one undoable edit, while Cancel leaves the notes unchanged.
#The Arrangement Playlist
The arrangement timeline|Intro > Verse > Chorus|The Playlist shows when clips play from left to right. Separate lanes help you see which musical parts overlap.
Adding audio and patterns|Audio clip > Playlist < Pattern clip|Place a pattern to play a repeating musical idea. Add an audio clip when you want a recording or rendered sound at a specific time.
Importing audio and stems|Select files > Drop together > Aligned lanes|Drag an audio file into the Playlist to import it. Drop multiple stems together so their start positions line up on separate lanes.
Moving and resizing clips|Grab body > Move clip > Trim edge|Drag the clip body to change its position and use its edges to adjust the visible duration. Keep Snap enabled when edits should land on grid divisions.
Creating song sections|Intro > Main section > Ending|Lay out contrasting sections by repeating clips where the parts should stay familiar and leaving space where they should change. Listen through the joins so transitions feel intentional.
Navigation, zoom and loops|Scroll > Zoom on ruler > Loop range|Scroll to reach another section and zoom over the ruler to see it in more detail. Highlight a range and use Loop to work on one passage repeatedly.
Exporting selections|Highlight > Export dialog > Output file|Use the export controls to render the full arrangement or the range you intend to share. Confirm the chosen mode before starting the render.
Project Audio and unique samples|Patterns > Project Audio > Place clip|Project Audio lists sources used in the Playlist. Repeated placements can share the same source while each clip keeps its own trim and position. Use Make Unique for an independent clip and Make Unique as Sample to create a separate asset.
Playlist and Piano Roll snap|Free > Divisions > Bar|Choose Free for unrestricted placement or select 1/16, 1/8, 1/6, 1/4 or 1/2. The 1/6 setting gives triplet timing, and Bar follows the time signature. Zoom changes the visible grid without changing the snap interval.
Crown tools in the Playlist|Tools > Engineer > Master|Open Crown Engineer from Playlist Tools and review the proposed changes. Crown Master becomes available after a current Engineer analysis is approved. Compare the original and preview before applying changes.


)KKS",
R"KKS(#Mixer & Signal Flow
The mixer interface|Source channel > Mixer strip > Master|Each strip lets you adjust how one source or group reaches the mix. Find the assigned strip and look for meter activity while the song plays.
Volume, pan, mute and solo|Fader > Pan > Mute or solo|The fader changes the level and pan changes left-to-right placement. Mute silences a channel, while solo helps you listen to a selected part in isolation.
What are channel inserts?|@inserts|Channel inserts add effects to an individual sound. They process audio in order, from top to bottom. Use EQ to shape vocals, compression to control dynamics and reverb to create space.
Signal flow and order|Source > Insert 1 > Insert 2 > Output|Each insert hears what the previous stage gives it. If you change their order, you may hear a different result even when the settings stay the same.
Assigning mixer channels|Instrument or clip > Assigned channel > Master|Route a source to the mixer strip where you want to control it. The Playlist clip context menu can set a mixer assignment, and grouped sources can share a bus.
Gain staging|Input level > Insert headroom > Output meter|Keep signals below clipping before and after each effect. Compare levels when bypassing a processor so a louder signal does not automatically seem better.
The master channel|Tracks > Master inserts > Output|The master collects the output of your mix, including tracks routed through buses. Its meters help you check the level of the finished stereo signal.
Understanding the stereo field|@stereo|Panning places sound between the left and right speakers. Volume and reverb influence how close or distant a sound appears. The illustrated metal mix is one example, with wide guitars and centered kick, snare, bass and lead vocals.
Left, center and right placement|@pan|Move the guitar icon left or right to see where a panned source sits relative to the listener. Reset pan returns it to the center.
Depth through volume and reverb|Dry and forward > Reverb and distance > Listener|A clearer, louder dry signal often feels closer. Lowering its level or increasing the amount of room sound can make it feel farther away.
Frequency overlap|Kick and bass > Shared low end > Separate roles|Two sounds with strong energy in the same region can hide details in one another. Listen together before using level, arrangement choices or EQ to give each part a clear role.
Stereo width and balance|Left level > Center > Right level|A wide mix still needs a stable center and a sensible balance between sides. Use panning and level together so one side does not feel unintentionally heavier.
Mono compatibility|Left and right > Mono sum > Listen|Summing to mono helps reveal sounds that weaken when left and right are combined. Check essential elements in mono as well as in stereo.
Example soundstage — Metal|@stereo|This example keeps the kick, snare, bass and lead vocal centered while separate rhythm guitar performances sit wide. Move those positions when another balance fits the song.
Example soundstage — Rock|@rock|This example places guitars to opposite sides and puts the bass and lead vocal near the middle. Overheads supply width around the kit without moving the whole rhythm section to one side.
Example soundstage — Pop|@pop|A centered lead vocal and bass leave room for layered keys and harmonies to spread. Use the arrangement’s focal point to decide how wide the other parts need to be.
Example soundstage — Hip-hop|@hiphop|A centered lead and low end can anchor wider textures, keys and ad-libs. Check that quiet details remain audible beneath the beat.
Example soundstage — Acoustic|@acoustic|Try a focused lead with only modest separation between the guitar and other instruments. Room sound can provide depth while leaving the main performance easy to locate.

)KKS",
R"KKS(#MIDI & Virtual Instruments
What MIDI is|Note on > Pitch and velocity > Note off|MIDI carries instructions such as what note to play, how hard to play it and when to stop. A receiving instrument turns those instructions into sound.
MIDI and audio|MIDI instructions > Instrument > Audio signal|A MIDI note stays editable as a musical instruction. An audio clip stores a recording of sound and does not need the original instrument to play back.
Controlling a virtual instrument|Piano Roll > Virtual instrument > Mixer|Select an instrument channel and write notes in its Piano Roll. The instrument produces audio that you can balance on its assigned mixer strip.
Using a MIDI controller|MIDI keyboard > Enabled input > Selected instrument|Connect the controller and enable its available MIDI input in your setup. Select a playable instrument and try a note before recording a performance.
Velocity and articulation|Velocity > Instrument response > Articulation|Velocity represents the intensity of a note strike. Articulations are different playing techniques, and their triggers depend on the selected instrument.
Keyswitches|Switch note > Select articulation > Play note|A keyswitch tells an instrument to change how it plays subsequent notes. Check the instrument’s keyswitch map, since the same MIDI pitch may mean something different in another instrument.
VST3 instruments and effects|MIDI → Instrument > Audio → Effect|A VST3 instrument makes audio from notes or other events. An effect processes audio that already exists, typically in a mixer insert.

)KKS",
R"KKS(#The KK Ecosystem
KingKGuitar|@KKG|Insert KingKGuitar on a recorded guitar’s mixer strip to shape its tone with amp and cabinet processing. Use a preset as a starting point, then adjust gain and match the output level as you audition.
KingKBass|@KKB|Insert KingKBass on a bass audio channel. Compare the clean DI blend with a driven amp and cabinet sound, and use the bass presets to hear different starting points.
KingKDrums|@KKD|Load KingKDrums as an instrument, then build grooves in the Beat Rack or Piano Roll. Try kit and mixer presets, import a compatible kit, and use Split to Mixer when you need individual drum returns.
KingKVox|@KKV|Insert KingKVox on a vocal mixer channel and audition a vocal preset. Adjust its processing on a real take and compare it at similar loudness with bypass on and off.
Crown Guitar, Crown Bass and Double-Tracked Guitar|@Guitar|Add a Crown string instrument from the Plugins browser and play it from MIDI. In its editor, use the available tuning and articulation controls to shape the performance, and audition the double-tracked option when writing wide rhythm parts.

)KKS",
R"KKS(#Crown Suite
Crown Engineer|@Engineer|Open Crown Engineer from Playlist Tools and optionally browse for or drop a reference mix. Analyze to review active channels by balance, clarity, stereo and dynamics. Expand a card for details, select changes and compare A and B before applying. Analyze again after editing the mix.
Crown Master|@Master|After approving a current Engineer analysis, open Crown Master from Playlist Tools. The tonal graph compares measured original and preview audio, and the cards summarize loudness, peaks, dynamics and stereo balance. Adjust strength, compare A and B, and apply the changes you want.
Crown Compressor|@Compressor|Add Crown Compressor to a mixer insert to reduce wide level swings. Start with threshold and ratio, then adjust attack and release while listening for how the transients change.
Crown Reverb|@Reverb|Add Crown Reverb when a dry track needs space. Adjust the balance of dry and reverberant sound and listen to the tail between phrases.
Crown Delay|@Delay|Add Crown Delay when you want repeats behind the source. Adjust delay time, feedback and the wet balance against the song rhythm.

Tiara EQ|@Tiara|Shape the tone of a track with two adjustable bands. Start with a small cut around 250 Hz and adjust Q to control how wide the cut is. Enable Dynamic to make the first band respond to level.
Sceptre Saturator|@Sceptre|Add harmonics with Drive, then use Colour and Tone to shape their character. Try 6 dB of drive on a bass track and lower Output to compare at a similar level.
Royal Gate|@Royal|Reduce quiet background sound between phrases with Threshold and Range. Start near -38 dB threshold, then adjust Attack, Hold and Release so the ends of notes remain natural.
Regalia De-Esser|@Regalia|Tame sharp consonants by setting the Low and High detection limits around the sibilance. Try 4 dB of reduction and lower Threshold until the strongest esses are controlled.
Monarch Pitch|@Monarch|Choose the song key and scale before adjusting Speed and Amount. A slower speed and higher Natural setting are useful starting points for a subtle vocal correction.
Majesty Vox Leveler|@Majesty|Even out vocal phrases with Target, Sensitivity and Speed. Start near -18 dB target and limit Max gain so quiet breaths do not rise too far.
Sovereign Denoiser|@Sovereign|Reduce steady background noise with Sensitivity and Reduction. Start with a modest 5 dB reduction and compare the result for unwanted changes to the voice.
Dynasty Half-Time|@Dynasty|Create rhythmic half-speed effects with Division and Transition. Enable Sync to follow tempo and try a short division on a drum loop. Blend with Mix to keep some of the original attack.
Imperial Limiter|@Imperial|Control peaks with Input, Ceiling and Release. Try a -1 dB ceiling and raise Input gradually while watching reduction. Leave headroom when the mix already sounds loud.

)KKS",
R"KKS(#Effects & Third-Party VSTs
Native and bundled tools|Browser > Instruments > Mixer effects|Use the Plugins browser to discover Crown Instruments, KK Instruments & Plugins and Crown Suite. The supplied extras include Kars and mda plugins, and the Beat Rack can also use samples and compatible SoundFonts.
Core effects|EQ > Dynamics > Space|EQ changes the balance of frequency ranges, while compression and gating change dynamics. A de-esser targets strong s sounds, reverb creates a tail and delay repeats the signal.
Installing VST3 plugins|Vendor installer > VST3 folder > DAW scan|Get a compatible Windows x64 VST3 from its vendor and follow the installation instructions. Scan for plugins in KingKStudio after installing it.
Scanning and locating plugins|Options > Manage Plugins > Scan|Open Manage Plugins to scan for installed plugins and check their status. If one is missing, confirm its format, architecture and location before rescanning.
Loading instruments and effects|Instrument → Beat Rack > Effect → Mixer|Load an instrument into the Beat Rack and feed it notes. Load an effect on a mixer strip that already receives audio.
Routing and presets|Source > Mixer insert > Preset|Route the track to its mixer strip, then open an insert to audition the available presets. Check output level when switching presets so the comparison is fair.
A simple processing chain|Cleanup EQ > Compressor > Reverb|Try filtering unwanted frequencies before compression and placing reverb later in the chain. Bypass each effect to hear what it contributes to the track.
Universal plugin wrapper|@Wrapper|The wrapper above a plugin provides channel enable, pan, volume, pitch and Mixer destination controls. Use its menu for plugin commands and its arrows to step through available presets. The keyboard priority button determines whether the plugin receives shortcuts first.
Wrapper settings and focus|@WrapperSettings|Open wrapper settings to inspect saved options and the manual latency offset. Use the interface tab to return to the plugin editor. Closing an editor leaves its processing active.
Sample properties and waveform|@Sample|Double-click a Beat Rack sample to open its settings. Use the waveform and boundary markers to choose the part of the source you want to play. Changes are saved with the channel while the source file remains intact.
Sample envelope and filter|@Envelope|Open the envelope page to shape a sample with attack, decay, sustain and release. Use the LFO and filter controls to explore movement and tone. Compare the result with the envelope bypassed.
Sample tuning and root note|@SampleMisc|Use the miscellaneous page to set the root note on the keyboard. Pitch and time controls change how the sample fits the song. Audition the result before returning to the Beat Rack.
Mixer routing and color|Source > Destination > Master|Set a source to destination 0 to send it to Master, or assign a numbered Mixer strip. Open the strip menu to choose a color and apply it. Routing and colors are saved with the project.


)KKS",
R"KKS(#Expand Your Studio
Exploring the studio|Overview > Category > Resource catalog|Open Help → Expand Your Studio or select it in the Plugins browser. Choose a resource category to find the catalog and the available content status.
Virtual instruments|Virtual Instruments > Compatible format > Beat Rack|Use the Virtual Instruments category to discover playable instruments and libraries. Check the format and intended host before downloading a resource.
Effects and processing tools|Effects > Check compatibility > Mixer insert|Look through the effects resources when you need a tool for mixing or sound design. After installing a compatible plugin, scan it and load it on a source that needs the effect.
Drums, samples, loops and MIDI|Drum Libraries > Samples & Loops > MIDI Packs|A drum library supplies sounds, and a MIDI pack supplies editable note instructions. A loop is audio you can place on the arrangement and repeat.
Installation and compatibility|Installation Guide > Format > License|Read the resource’s installation instructions and license. Confirm the operating system, plugin version or file format before adding it to KingKStudio.
Expanding your setup|Identify a need > Try one resource > Save what works|Choose a resource that fills a clear need, such as a room sound or an extra drum kit. Try it in a small project before relying on it in a larger production.

)KKS",
R"KKS(#User Libraries
The library browser|Packs > Search > Preview|Use the Packs browser to find factory and user sounds. Search by a meaningful name and preview a sample before using it.
Importing your samples|WAV file > Browser or drop > Beat Rack or Playlist|Bring a sample into the Beat Rack when you want it triggered by a pattern. Drop it onto the Playlist when it should play as an audio clip.
Organizing packs|Source folder > Drum or instrument folders > Descriptive names|Group sounds by instrument or project and use names you can recognize later. Keep related recordings and their maps together so referenced samples remain easy to locate.
Importing drum kits|Compatible kit > KKD Imported Kits > Audition pieces|In KingKDrums, use Imported Kits for a compatible library. Test key pieces, velocity response and articulations before committing the kit to a song.
Presets and resources|Adjust controls > Save preset > Recall|Save a reusable preset when you find settings you like. Keep a note of any samples, cabinet IRs or plugins that the preset depends on.
Maintaining a reusable library|Keep originals > Back up > Check references|Back up user libraries and projects together. Before reorganizing existing audio, check whether a project still references the old file path.

)KKS",
R"KKS(#Finishing Your First Song
Starting an empty project|New Project > Empty Beat Map > Save As|Start a new project with an empty Beat Map and save it with a recognizable name. Choose a tempo you can comfortably play or program against.
Creating a drum pattern|Kick > Snare > Hi-hat|Build a short beat with kick, snare and hi-hat first. Place the pattern on the Playlist and make a variation for another section.
Adding an instrument|Choose instrument > Write MIDI > Hear part|Add a virtual instrument and write a simple musical part in its Piano Roll. Play it with the drums and change the rhythm if the parts compete.
Recording a live part|Set input > Arm > Record take|Choose the correct interface input, set the level and arm the track. Record a short section over the backing track, then listen back before doing a full take.
Building the arrangement|Intro > Contrast > Ending|Give the song a beginning, a main section and a clear ending. Use clip repetitions and variations to make the transitions easy to hear.
Balancing the mix|Set levels > Pan > Add effects|Start with track faders and pan so you can hear each important part. Add effects when you can identify a specific issue or sound you want to create.
Basic mastering|Master meter > Gentle processing > Compare|Listen to the whole mix through the master channel and check its peaks. Apply gentle processing where it helps, and compare at similar loudness before deciding.
Exporting the song|Check range > Export audio > Listen to file|Export the arrangement to an audio file in the format you need. Play that file outside the DAW and check that the start, ending and levels sound right.
)KKS",
};

