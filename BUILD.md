Download [KingKStudio-Suite-V2.0.1-Source.zip](https://github.com/kingkcheifre/KingKStudio-Suite/releases/download/v2.0.1/KingKStudio-Suite-V2.0.1-Source.zip) for the complete build inputs, including dependency sources and factory media. Use that archive for the instructions below.
# Windows x64 source build

Extract the complete archive to a fresh short directory, for example C:\K2\source. Reserve adjacent build, mb, pubbin and publish directories for this build only. Use a Visual Studio 2022 x64 developer PowerShell with Windows SDK, .NET Framework 4.x compiler, CMake 3.31, Ninja, Git and Inno Setup 6. Use PowerShell 7.

Run the following from the extracted source directory.

    ./Build.ps1 -ISCC 'C:\Program Files (x86)\Inno Setup 6\ISCC.exe'

The installer appears in the sibling publish folder. The script does not install anything. JUCE, NAM core, ASIO headers, FST, mda SDK sources, Kars sources and the SoundFont are included. The SoundFont helper verifies the existing bank. Keep the complete dependency directories. The script uses the provided Windows Kars binary with corresponding upstream source under Kars. Do not substitute SDKs, personal captures or IRs.

CrownGuitar and CrownBass use DAW/Source/StringPlugin.cpp, DAW/Strings.cmake and the two CC0 banks in Strings. The shared preset and sizing headers belong at the archive root. Updates/Check.ps1 builds the integrated helper from CrownUpdates.cs, Discovery.cs and Stable.cs. Suite.iss expects the sibling pubbin layout created by Build.ps1.

For isolated checks install with /KKSQA=1 /NOICONS /VERYSILENT /NORESTART and /DIR pointing to a new disposable directory ending in Suite2. Run the installed DAW from that Suite2 directory with KKS_PREVIEW=1 and KKS_DAW_TEST_HOME and KKD_HOME set to fresh absolute test folders. Use --playlist-pass, --recording-panel and --device-flow separately. Playlist.txt covers Beat Rack routing and placement. Check Panel.txt and DeviceFlow.txt in the test profile. These tests use synthesized input and virtual drivers. Some older tests require local media or hardware.

The release build uses a clean DAW build and previously verified plug-in builds. A fresh source build can differ in timestamps, toolchain output, generated resources and metadata. Unchanged plug-ins were not recompiled in the final DAW pass.

## Permanent release requirement — complete suite version

Change only the numeric release in Updates/Crown.channel for each new patch or release. Use KingKStudio.Crown|MAJOR.MINOR.PATCH with no leading zeroes. Never abbreviate a patch version. Keep shortcut names, install identity, plug-in IDs and independent plug-in versions stable.

CMake reads that marker for the DAW and Windows resources. Updates/Check.ps1 generates the helper version during compilation. Both Inno scripts include Version.iss and must reject mismatched binaries. Package the exact marker beside the helper. The installed DAW identifies its own build even if another copy exists.

Before distribution, verify that the splash, KINGK STUDIO vX.Y.Z label, title, Help > About, footer, executable FileVersion and ProductVersion, installed Crown.channel, update checks, Windows Installed Apps name and version, and both package names agree. Keep the small label beside STUDIO without moving controls. Preserve splash artwork, animation and desktop shortcuts.

For each supported starting build, record its separate base version and verified SHA-256 inputs in DAWPatch.iss. Retire superseded exceptions when changing the base. Reject unknown files and downgrades. Rollback must restore the previous binaries, helper, marker and Windows registration together. Check apply, failed apply and rollback in isolation before owner testing. Never publish a mismatched build.

Build the offline helper with Updates/Check.ps1 -OutputDirectory <staging-directory>. Run Updates/Check.ps1 -Test for synthetic signed-package and rollback tests. Keep Version.iss, Updates/Crown.channel and Updates/Check.ps1 in all corresponding source archives. Supply DawFile and HelperFile to ISCC for DAWPatch.iss if using another staging path. Do not override the generated output filenames.
