# Known limitations

- KingKDrums can interrupt playback of user-imported kits. External rimshot and velocity articulations can map inconsistently. Both are deferred for maintenance. The owner reports normal factory kit and groove playback.
- The string instruments model some articulations from the supplied recordings. They do not provide a separate recording of every position or technique. Controller interpretation can vary by host.
- Device recovery cannot force a busy driver to release hardware. Monitor is intentionally disabled after changing endpoints. Physical ASIO switching and live listening still require confirmation on the target hardware.
- Use Windows x64 plug-ins. No 32-bit bridge is included. Third-party editor scaling and MIDI support depend on the host and plug-in.
- Export supports WAV and OGG. MP3 encoding is unavailable. Normal startup checks GitHub in the background. Help can retry if offline or rate limited. The updater requires an uploaded stable installer with a GitHub SHA-256 digest. Browser fallback requires manual checksum verification. Signed offline .kkpatch files require a publisher key and are unavailable in this release.
- Private NAM captures, external cabinet IR collections and third-party commercial kits are excluded. Relink your own media when opening projects that depend on it.
- Studio suggestions are local measurement and rule based. Loudness and peak estimates are not certified measurements. Test revisions by listening. No new conversational model or cloud service is included.
- Native compressor and exposed plug-in automation use control segments of up to 16 samples split at breakpoints. Plug-ins may smooth values internally. Restart playback after changing plug-in latency.
- Freeze individual returns or render a split-output instrument. Keep freeze caches with the project. Unfreeze before editing original processing.
- The in-app update detector expects KingKStudio-Suite-V<version>.exe. The local setup file uses the Windows-Setup name. For eventual release the identical installer must also be reachable under the expected asset name for existing clients.

