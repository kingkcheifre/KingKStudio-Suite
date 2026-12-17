Download [KingKStudio-Suite-V2.0.0-Source.zip](https://github.com/kingkcheifre/KingKStudio-Suite/releases/download/v2.0.0/KingKStudio-Suite-V2.0.0-Source.zip) for the complete build inputs, including dependency sources and factory media. Use that archive for the instructions below.
# Windows x64 source build

Extract the complete archive to a fresh short directory, for example C:\K2\source. Reserve adjacent build, mb, pubbin and publish directories for this build only. Use a Visual Studio 2022 x64 developer PowerShell with Windows SDK, .NET Framework 4.x compiler, CMake 3.31, Ninja, Git and Inno Setup 6. Use PowerShell 7.

Run the following from the extracted source directory.

    ./Build.ps1 -ISCC 'C:\Program Files (x86)\Inno Setup 6\ISCC.exe'

The installer appears in the sibling publish folder. The script does not install anything. JUCE, NAM core, ASIO headers, FST, mda SDK sources, Kars sources and the SoundFont are included. The SoundFont helper verifies the existing bank. Keep the complete dependency directories. The script uses the provided Windows Kars binary with corresponding upstream source under Kars. Do not substitute SDKs, personal captures or IRs.

CrownGuitar and CrownBass use DAW/Source/StringPlugin.cpp, DAW/Strings.cmake and the two CC0 banks in Strings. The shared preset and sizing headers belong at the archive root. Updates/CrownUpdates.cs builds the offline helper. Suite.iss expects the sibling pubbin layout created by Build.ps1.

For isolated checks install with /KKSQA=1 /NOICONS /VERYSILENT /NORESTART and /DIR pointing to a new disposable directory ending in Suite2. Run the installed DAW from that Suite2 directory with KKS_PREVIEW=1 and KKS_DAW_TEST_HOME and KKD_HOME set to fresh absolute test folders. Use --playlist-pass, --recording-panel and --device-flow separately. Playlist.txt covers Beat Rack routing and placement. Check Panel.txt and DeviceFlow.txt in the test profile. These tests use synthesized input and virtual drivers. Some older tests require local media or hardware.

The release build uses a clean DAW build and previously verified plug-in builds. A fresh source build can differ in timestamps, toolchain output, generated resources and metadata. Unchanged plug-ins were not recompiled in the final DAW pass.
