# KingKStudio v2.0.2 Windows x64 verification

One unsigned full installer is supplied under two byte-identical names. The Suite-V filename supports existing 2.0.1 clients. Crown tools ship inside KingKStudio.

## Integrated updater

- Normal DAW startup launches the helper once as a separate process outside the discovery timer. Test and preview modes do not schedule updates. The installed startup helper exited silently against the public endpoint with 2.0.1 latest before publication. The DAW dispatch was checked in source. No live future release was published for testing.
- The prior installed Help check was retained. Ten manual detection cases passed for each of the 2.0.1 and 2.0.2 helpers, including newer, equal, older, offline, malformed, draft, prerelease, wrong filename, wrong URL and incomplete upload. Tests used simulated GitHub responses. Existing 2.0.1 clients use browser download.
- Startup fixtures exercised current, offline, notification and Remind Me Later. A simulated open DAW blocked setup. Declining confirmation did not launch the fixture, accepting ran a harmless local test executable. No automated session closure. Save your work and close the DAW and plug-in hosts before installing. The browser link is a manual fallback. Verify browser downloads yourself.
- The actual downloader read the expected size and SHA-256 digest from fixture asset metadata. A loopback server served the full installer. HTTP 404, truncation, cancellation at 1% and a one-byte change all prevented acceptance. Successful download reached 100% and passed SHA-256. The helper rechecks the downloaded file before launch. This protects against corruption but does not replace publisher signing.
- Real in-place setup test using the verified download over an isolated 2.0.1 install. All 855 managed hashes matched. Test project, preset, settings, workspace XML, custom content and unmanaged project were retained. The host probe first used the wrong working directory and missed its VST3 folder. It passed when run from the suite root as configured by the shortcut. Uninstall removed all managed files and kept the unmanaged project and custom fixture. Test mode suppresses shortcuts and Windows registration. No test of a registered upgrade on a normal Windows profile.
- Signed offline .kkpatch delivery remains unavailable without a production key. Normal full installer updates use GitHub's stable release asset digest.

## Production regression

The owner-approved candidate passed all 12 commands. Those results are retained for unchanged functionality. The final rebuild changed only startup dispatch, updater, packaging and documentation. Focused upgrade and host tests above used the new package.


- phase2-a, playlist-pass, phase2-ui, crown-instruments and crown-flow covered note editing, expression, expansion beyond the opening measure, chopping, fades, timeline, MIDI and instrument workflows. Both Crown instruments produced output at 44.1, 48 and 96 kHz.
- suite-host verified hosted instruments, processing, MIDI and return handling. Cached KingKGuitar, KingKVox and KingKDrums component checks also completed with zero failures. The first guitar check lacked a NAM fixture. Rerun used a generated three-tap linear test model outside the release. No private model was used.
- studio-review and production-metrics covered classification, text instructions, changing references, selective approval, rejection, revision, gain-matched preview, undo, redo and project recall. On the synthetic test mix with the same Break Beat reference, aggressive and quiet instructions yielded −10.8 and −19.1 LUFS-I. With the quiet instruction, switching to Twilight Arp yielded −14.4 LUFS-I. These are internal estimates.
- compressor-check and engineering-check covered native and internal hosted processing. Steady reduction 13.485 dB at 4:1. Sidechain detector output changed from 0.0500 to 0.0068. Native and hosted automation changed at sample 12000. mda automation changed RMS from 0.039811 to 0.075901. Parallel and cascaded paths aligned at 687 samples. Frozen null 0.0000000 at displayed precision. Legacy bypass, project reopening, MIDI restoration, region printing and transient markers passed.
- A separate compiled test of the release PathDelay and CrownSplit implementation using JUCE buffers verified inverted stereo impulses at delays 0, 1, 127, 513 and 8192 samples across blocks and polarity XML recall.
- recording-panel and device-flow covered uninterrupted synthetic recording and simulated device rollback. No physical ASIO, live MIDI hardware, listening or external host compatibility matrix is claimed.

## Distribution evidence

The first internal setup exposed stale compressor Windows metadata. The staged build definition now depends on Crown.channel and the Windows resource was regenerated. The final Setup, DAW, updater, channel and compressor identify 2.0.2. Independently versioned existing instruments and processors retain their identities. 855 installed files matched the staged payload byte-for-byte. The final uninstaller removed all 855 and retained the untracked test project. Installer tests used /KKSQA=1 with isolated directories, suppressing production uninstall registration and shortcuts. No production registration, desktop shortcut replacement or signing test is claimed.

The 5,372 archive entries were stream-hashed against the staged source. The archive contains build scripts, suite targets, updater, headers, factory material, licences and bundled dependency source. The check did not perform a full fresh-machine rebuild. Private history, generated test profiles, personal captures, IR packs, original photographs, signing material and unrelated presentation files were excluded. The privacy scan found only a generic public Windows example in the JUCE path search. The 781-row content ledger covers source media and related files. See Media.md for ownership and third-party terms.
