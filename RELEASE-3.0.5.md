# KingKStudio 3.0.5

This maintenance release brings KingKDrums 1.0.4 and production reliability improvements to the Windows suite.

## KingKDrums 1.0.4

The modernized Kit View, Mixer and Grooves include the approved artwork, corrected cymbal mappings, eight factory presets and Classic Metalcore as the default. MuldjordKit 3.0 provides 302 multichannel recordings across 16 microphone channels. The Splash uses the licensed Naked Drums recordings and GM note 55.

![KingKDrums Kit View](https://github.com/kingkcheifre/KingKStudio-Suite/releases/download/v3.0.5/KKD-Kit-View.png)

![KingKDrums Mixer](https://github.com/kingkcheifre/KingKStudio-Suite/releases/download/v3.0.5/KKD-Mixer.png)

![KingKDrums Grooves](https://github.com/kingkcheifre/KingKStudio-Suite/releases/download/v3.0.5/KKD-Grooves.png)

## Production and reliability

- Corrected Arrange Playlist mouse hit testing and selection across the expanded grid.
- Professional export workspace with multitrack and stem rendering, wet/dry processing, WAV and FLAC, export presets, queue, loudness analysis and click-track export.
- Isolated rendering, dependency validation, transactional saves, recovery snapshots and portable project media collection.
- Freeze, Unfreeze, Bounce and Consolidate improvements, plus a modernized generic plugin parameter editor.

## Known limitations

- Full live third-party plugin process isolation remains unfinished.
- Independent Playlist track export has limitations when rows share a source.
- Physical recording and audible real-time export monitoring remain unverified.
- Pre-existing KKD choke and workspace assertion failures were also reproduced on the previous executable.

## Downloads

[Download the Windows online installer](https://github.com/kingkcheifre/KingKStudio-Suite/releases/download/v3.0.5/KingKStudio-v3.0.5-Online-Setup.exe)

The online setup downloads and verifies the matching installer volumes automatically.

- Installer volumes, all in the same folder
  - [Setup](https://github.com/kingkcheifre/KingKStudio-Suite/releases/download/v3.0.5/KingKStudio-3.0.5-Windows-Setup.exe)
  - [Data volume 1](https://github.com/kingkcheifre/KingKStudio-Suite/releases/download/v3.0.5/KingKStudio-3.0.5-Windows-Setup-1.bin)
  - [Data volume 2](https://github.com/kingkcheifre/KingKStudio-Suite/releases/download/v3.0.5/KingKStudio-3.0.5-Windows-Setup-2.bin)
- Complete source archive, download both parts
  - [Part 1](https://github.com/kingkcheifre/KingKStudio-Suite/releases/download/v3.0.5/KingKStudio-3.0.5-Source.zip.001)
  - [Part 2](https://github.com/kingkcheifre/KingKStudio-Suite/releases/download/v3.0.5/KingKStudio-3.0.5-Source.zip.002)

To join the source on Windows, run this command in Command Prompt in the download folder

```bat
copy /b KingKStudio-3.0.5-Source.zip.001+KingKStudio-3.0.5-Source.zip.002 KingKStudio-3.0.5-Source.zip
```
- [SHA-256 checksums](https://github.com/kingkcheifre/KingKStudio-Suite/releases/download/v3.0.5/SHA256SUMS.txt)

Licensing and attribution for the included libraries are in the installed Notices folder and the source archive.