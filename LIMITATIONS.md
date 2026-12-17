# Known limitations

- KingKDrums can interrupt playback of user-imported kits. External rimshot and velocity articulations can map inconsistently. Both are deferred for maintenance. The owner reports normal factory kit and groove playback.
- The string instruments model some articulations from the supplied recordings. They do not provide a separate recording of every position or technique. Controller interpretation can vary by host.
- Device recovery cannot force a busy driver to release hardware. Monitor is intentionally disabled after changing endpoints. Physical ASIO switching and live listening still require confirmation on the target hardware.
- Use Windows x64 plug-ins. No 32-bit bridge is included. Third-party editor scaling and MIDI support depend on the host and plug-in.
- Export supports WAV and OGG. MP3 encoding is unavailable. Help checks the latest stable release on demand. GitHub rate limits may delay checks. The browser downloads the full installer. Signed offline .kkpatch files require a publisher key and are unavailable in this release.
- Private NAM captures, external cabinet IR collections and third-party commercial kits are excluded. Relink your own media when opening projects that depend on it.
