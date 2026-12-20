# KingKStudio v2.0.25 Windows x64 verification

Incremental Windows x64 build from a9fd8f7. 20 navigation, rendering and instrument checks, three horizontal marquee checks and 202 regressions passed on SHA-256 835D8BB7B91C779AD6CEAF77ACDB268467F7D827094A6A801206396B42ECA1A1.
Stems test copies at 44100 Hz, 1024 frames, 30 audio lanes, 53 slots, 25 KKG and nine Nova. Sustained DSP 21.27% and 22.86%, post-tail 0.44% and 0.42%. No missed deadlines in 4305 and 3334 simulated callback blocks. Isolated update, rollback and content probes passed.
Existing native instruments retain numeric patch IDs and favorites keys. Old hosted projects retain their original VST3 processor and editor to preserve state. New Crown entries use the native editor. JUCE paint and input handlers were exercised via command line. No physical device or manual visual QA.
The 225 checks comprise 202 existing regressions and 23 navigation, rendering and instrument checks. These are automated results, not hardware benchmarks.

A clean isolated v2.0.2 install upgraded to v2.0.25, retaining a project probe. All 17 tracked installed components and the staged suite binaries matched. The release archive passed 5,424 file hash checks. Gallery capture used the approved build and isolated demo content. The old gallery test expects removed duplicate hosted entries, so its hosted drag checks no longer apply. The routing capture passed before a separate optional MIDI fixture was missing.
