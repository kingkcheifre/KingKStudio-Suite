# Release priorities
1. Confirm source and artwork rights, dependency source access and clean-machine rebuilds.
2. Exercise real upgrades, uninstall recovery, live MIDI, Focusrite recording and representative sessions.
3. Expand hardware and host coverage, editor scaling tests and localization with community feedback.
No dates or universal compatibility guarantees.
## Permanent release requirement — complete suite version

Change only the numeric release in Updates/Crown.channel for each new patch or release. Use KingKStudio.Crown|MAJOR.MINOR.PATCH with no leading zeroes. Never abbreviate a patch version. Keep shortcut names, install identity, plug-in IDs and independent plug-in versions stable.

CMake reads that marker for the DAW and Windows resources. Updates/Check.ps1 generates the helper version during compilation. Both Inno scripts include Version.iss and must reject mismatched binaries. Package the exact marker beside the helper. The installed DAW identifies its own build even if another copy exists.

Before distribution, verify that the splash, KINGK STUDIO vX.Y.Z label, title, Help > About, footer, executable FileVersion and ProductVersion, installed Crown.channel, update checks, Windows Installed Apps name and version, and both package names agree. Keep the small label beside STUDIO without moving controls. Preserve splash artwork, animation and desktop shortcuts.

For each supported starting build, record its separate base version and verified SHA-256 inputs in DAWPatch.iss. Retire superseded exceptions when changing the base. Reject unknown files and downgrades. Rollback must restore the previous binaries, helper, marker and Windows registration together. Check apply, failed apply and rollback in isolation before owner testing. Never publish a mismatched build.
