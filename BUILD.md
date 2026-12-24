# Build KingKStudio Suite

Use Windows x64, Visual Studio C++ build tools, the Windows SDK, CMake, Ninja, the .NET Framework C# compiler and Inno Setup. The matching source archive includes the required JUCE, NAM, ASIO interface, FST and other covered sources. Consult THIRD-PARTY-NOTICES.md before redistribution.

From a Visual Studio developer PowerShell, run .\Build.ps1 -ISCC 'C:\Program Files (x86)\Inno Setup 6\ISCC.exe'. The script builds the suite into a fresh sibling build and pubbin directory, then creates the installer. Use a clean parent directory without an existing pubbin folder. The Crown.channel file supplies the suite version. See individual CMakeLists.txt files for targets and test options.

For the single-download Windows setup and updater, see [online setup](Updates/README-Online.md).
