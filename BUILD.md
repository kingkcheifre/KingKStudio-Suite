# Build KingKStudio v2.0.25 on Windows x64

Extract the entire source archive to a short, clean directory, for example C:\K2\source. Use a new parent directory without build, mb, pubbin or publish siblings. Use PowerShell 7 with the Visual Studio 2022 x64 developer environment, Windows SDK, .NET Framework 4.x compiler, CMake 3.31, Ninja and Inno Setup 6.7.3. Use UTF-8 compiler input (set $env:_CL_='/utf-8 /bigobj' if needed).

    ./Build.ps1 -ISCC 'C:\Program Files (x86)\Inno Setup 6\ISCC.exe'

The script verifies FluidR3_GM.sf2, configures local JUCE, NAM, ASIO and FST inputs, builds the DAW, suite components, internal Crown modules, two mda classes and updater, then compiles Suite.iss into the adjacent publish directory. The script does not install the program. Updates/Crown.channel drives the DAW, updater and Inno Setup through Version.iss. See AGENTS.md for the one-time version increment and mandatory release checks. Use ./BuildPatch.ps1 with -Stage pointing to a new local directory containing the compiled KingKStudio DAW.exe and the hosted KingKDrums.vst3 module file from Contents/x86_64-win. This packages a local patch only. The toolchain and Windows system libraries are external prerequisites.

Use the supplied Kars-vst.dll from DPF-Plugins v1.7. Its source, makefiles and notices are in Kars. The upstream Makefile in Kars/DPF-Plugins-1.7/plugins/Kars provides the vst2 target with a suitable GNU/MinGW Windows x64 environment. The included DLL is hash-pinned in THIRD-PARTY-NOTICES.md. mda SDK revisions are listed in MDA-Sources.txt.

Original generator scripts are included where available. No regeneration of samples, kit, logos, icons or textures is required. KKD/prepare.py documents the conversion from original third-party packs. Use the included derived bank and mappings. Do not add local recordings, personal captures or IRs. See Notices/Media.md.

This is a source build recipe, not a claim of bit-identical compiler output. The release uses the Crown modules inside the application directory. No separate Crown plug-in package is part of this release.

## v2.0.25 MP3 support

Place the following beside the DAW in LAME-3.100-x64 – lame.exe, the original archive named lame.tar.gz, COPYING, README, LICENSE and NOTICE.txt containing this acknowledgment.

KingKStudio uses LAME 3.100, a replaceable, separate command-line encoder.
Copyright the LAME developers. https://lame.sourceforge.io/  www.mp3dev.org
See LICENSE and COPYING (GNU Library General Public License v2) and individual source headers.
Unmodified source included as lame.tar.gz from https://deb.debian.org/debian/pool/main/l/lame/lame_3.100.orig.tar.gz
SHA-256 ddfe36cab873794038ae2c1210557ad34857a4b6bdc515785d1da9e175b1da1e
Extract, then from lame-3.100 in an x64 Visual Studio developer shell run
nmake /f Makefile.MSVC MACHINE=/machine:X64 ASM=NO MSVCVER=1400 lame.exe
The executable is output\lame.exe. Close the DAW to replace it with a compatible rebuild.

The distribution archive stages KingKBass from the KKG build and Crown Delay and Reverb from Space. Extract LAME-3.100-x64/lame.tar.gz and follow NOTICE.txt. Place the built encoder at LAME-3.100-x64/lame.exe before compiling Setup.
