# KingKStudio v2.0.30 — The Crown Suite

This Windows x64 release brings together the workspace, plugin browser and editing changes since v2.0.25.

## v2.0.26 — Workspace and plugin browser

- Choose a four-drum project, an empty Beat Map or your saved workspace from File → New Project. Applying a layout keeps the current song intact.
- Save your workspace, restore the factory layout and choose startup behavior in Settings → Startup & Layout.
- Browse native plugins by category. Expand the arrow beside a name to see its preview. The 12 built-in previews work offline and scale with the browser. Turn off Show Plugin Thumbnails for a text-only list.
- Double-click a name or preview to load it. Drag instruments to the Beat Rack and effects to a mixer strip or specific insert. Occupied slots ask before replacement. Escape cancels the drag. Crown Engineer and Crown Master retain their dedicated master rows.
- Packs and third-party plugin management remain available from the browser header.

## v2.0.27 — Moving notes and clips

Moving a Piano Roll note, Playlist pattern or audio clip accounts for where you grabbed it, the visible timeline and the snap grid when you drop it.

## v2.0.28 — Cursor tracking

Held notes and clips follow the live pointer in editor coordinates. Playlist moves account for different track heights and suspend automatic playhead following during the drag.

## v2.0.29 — Continuous edge scrolling

Hold a note, pattern or audio clip at an editor edge to keep scrolling. Drag toward a corner to scroll horizontally and vertically together without releasing the mouse.

## v2.0.30 — Beat Rack step toggle

Click a step to turn it on or off. Notes at the channel’s default pitch keep the step grid available, even after timing or length edits. Changing pitch in the Piano Roll shows the miniature note preview. Returning all notes to their default pitch restores the grid.

# KingKStudio v2.0.25 — The Crown Suite

See RELEASE.md for the cumulative changes since v2.0.2.

Arrange and Piano Roll keep the selection anchor during vertical edge and wheel scrolling. Right-click blank grid space to clear highlights. Piano Roll uses one toolbar and scales pitch rows during wide zoom. Crown Guitar and Crown Bass use the native string editor for new tracks, with legacy hosted recall and a KingKBass cabinet shortcut.

# KingKStudio v2.0.24 — The Crown Suite

Local review only. Allocate KKD returns in drum order in the nearest available consecutive block, preferring the twelve channels immediately after the kit.

# KingKStudio v2.0.23 — The Crown Suite

Local review only. Clear collapsed ruler selections, zoom with the wheel, share KKG on clip edits, route KKD via its host and show load/export progress with dated export folders.

# KingKStudio v2.0.22 — The Crown Suite

Local review only. Reconcile stem scheduling, silent amp gating, graph reuse, idle sleep and split fade continuity.

# KingKStudio v2.0.21 — The Crown Suite

Local review only. Restore the v2.0.19 graph lifecycle and correct silent insert scheduling.

# KingKStudio v2.0.20 — The Crown Suite

Local review only. Reduce idle graph work and repeated slicing costs. Separate callback overruns from driver XRUN reports. Add bundled LAME MP3 export, metadata validation, safe filenames, compact render progress, persistent caption controls, Piano Roll velocity resizing and mixer rack presets.

# KingKStudio v2.0.19 — The Crown Suite

Local review only. Transport graph reuse and transition smoothing.

# KingKStudio v2.0.18 — The Crown Suite

Local review only. Dedicated KingKBass amplifier, compression, crossover, DI and cabinet processing with eight bass presets.

# KingKStudio v2.0.17 — The Crown Suite

Local review only. Piano Roll marquee edge scrolling preserves the musical anchor.

# KingKStudio v2.0.16 — The Crown Suite

Local review only. Piano Roll edge scrolling, cached note rendering and fewer audio graph rebuilds during song playback.

# KingKStudio v2.0.15 — The Crown Suite

Local review only. KKD Mixer now loads Raw / Dry and seven genre mixes into the actual channel strips. Legacy mix offsets convert on recall.

# KingKStudio v2.0.14 — The Crown Suite

Local review only. Accelerated Crown analysis for long songs, stereo-only output corrections and more responsive measured band, masking and level adjustments.

# KingKStudio v2.0.13 — The Crown Suite

Local review only. KKD gains eight internal Mix Ready choices and saves the selection in kit and project state. Song and Pattern transport now retain the chosen playback start across Space cycles and support a second Stop to rewind.

# KingKStudio v2.0.12 — The Crown Suite

Local review only. Independent Crown windows, synchronized transports, live mixer and mastering comparisons, expandable proposals, cached analysis and revision handling.

# KingKStudio v2.0.11 — The Crown Suite

Local review only. Engineer and Master support contextual revisions, protected parts, role confidence and adaptive reference targets. The render worker uses independent plugin instances and caches reference measurements. Master groups EQ controls below the graph and moves crossover controls outside the plot.

# KingKStudio v2.0.10 — The Crown Suite

Local review only. The master rack adds reversible Crown Engineer channel changes and Crown Master ahead of the existing limiter on new projects. Engineer offers Simple and Advanced views. Master adds four-band imaging, adjustable dynamics, preset auditioning and a live meter bridge. Use insert power buttons for bypass. Double-click or middle-click mixer faders to reset and right-click for exact entry.

# KingKStudio v2.0.9 — The Crown Suite

Local review only. Double-click a DAW control for numeric entry. Mixer volume uses linear gain percentages with 0 dB at 100%. Middle-click resets channel faders to 0 dB and master to -3 dB. Space toggles Play and Stop while Pause retains the position. Highlighted ranges play once or repeat with Loop. Master inserts now share the mixer rack layout, with the existing limiter in the last slot by default.

# KingKStudio v2.0.8 — The Crown Suite

Local review only. KingKBass shares KingKGuitar's editor and adds bass rigs, clean crossover blend and frequency-selective drive. In Crown Engineer use Output → Room reverb for channel ambience. Crown Master uses the LUFS control and Output → Ceiling to measure and constrain its proposal. The assistants use local signal measurements, reference recordings and rule-based prompts.

# KingKStudio v2.0.7 — The Crown Suite

Local review only. Click the Piano Roll ruler to seek, drag to select. Space pauses and resumes, Stop returns to the beginning. Scrub beneath the time readout beside Song. Right-click a pattern while stopped to permanently delete its source and placements.

# KingKStudio v2.0.6 — The Crown Suite

Local review only. Piano Roll edge scrolling and theme-aware note feedback. Crown Reverb and Crown Delay added as native track, bus and master effects and Windows VST3 bundles.

# KingKStudio v2.0.5 — The Crown Suite

Local review only. Idle effect processing, Playlist navigation, native KKD split and sizing, Piano Roll and View cleanup, Crown close controls, background project analysis and configurable atomic recovery.

# KingKStudio v2.0.4 — The Crown Suite

Local review only. Integrated window controls, clip double-click editing, pattern selection by wheel or list, note and waveform previews, aligned step cells, clearer mixer and drum controls, stopped instrument audition, consolidated instrument choices and independent Playlist row mute and solo. Row height resizing is confined to header boundaries.

# KingKStudio v2.0.3 — The Crown Suite

Local review only. Adds Crown mixer inserts, direct MIDI instrument selection, hosted KKD splitting, two-edge Playlist trims, aligned multitrack drops, current-pattern placement and clip routing.

# KingKStudio v2.0.2 — The Crown Suite

This Windows x64 update brings project-aware mixing, mastering and dynamics into KingKStudio. Open the View menu for Crown Engineer, Crown Master and master compression. Right-click a mixer channel for compression, automation, sidechain input and rendering.

## Mixing and mastering
- Analyze channels or the stereo mix, enter production instructions and load reference recordings. Local rules and measured audio features guide editable proposals. Artist descriptions are stylistic hints. There is no automatic access to an artist's recordings or guarantee of matching a production.
- Preview with gain matching, revise a proposal, accept selected changes or reject it. Keep an original project copy before saving.
- Crown Compressor offers peak and RMS detection, adjustable timing and knee, four circuit styles, multiband thresholds and splits, external key input, parallel mix, gain-reduction history, interactive transfer and presets.

## Production
- Expanded Piano Roll navigation, performance expression, timeline selection and Playlist editing.
- Updated Crown Guitar and Bass instruments, configuration-specific visual feedback and tuning. Refined KingKGuitar, KingKVox and KingKDrums editors.
- Record automation using the parameter write control. Edit clips in the Playlist. Hosted targets need stable automatable IDs.
- Compensate parallel mixer paths, adjust polarity and sample delay, mark transients, freeze or restore channels and render selected regions to new muted lanes.

## Updates

Startup checks for a newer stable release in the background. Help still offers manual checks. Download with progress, cancel or defer until next launch. Setup requires a verified SHA-256 digest, a closed DAW and confirmation when launched through the integrated downloader. Browser downloads require manual verification.

## Distribution
Install the complete suite. No separate Crown download or subscription is required. See INSTALL.md, LIMITATIONS.md and Notices/Media.md. Source and notices accompany this version under AGPL-3.0-only and the applicable third-party terms. Preserve projects and original media before upgrading.
