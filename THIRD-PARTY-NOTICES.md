# KingKStudio Suite 2.0.0 • third-party notices
See COPYRIGHT.md, LICENSE and TRADEMARKS.md. Installed notices are under Notices. Original software is AGPL-3.0-only. Third-party materials retain their own terms.

| Item | Version and provenance | Terms and action |
|---|---|---|
| JUCE | 8.0.6, pinned by all four CMake projects | AGPLv3. See module notices including FLAC, HarfBuzz, JPEG, Ogg/Vorbis, PNG, SheenBidi and zlib in DAW/notices. Distribute corresponding source with the binaries. |
| Steinberg VST3 | headers shipped with JUCE 8.0.6, 2024 notice | GPLv3 option in DAW/notices/VST3.txt. Do not substitute terms of a later SDK. |
| Steinberg ASIO | 2.3.5, 2026 notice | GPLv3 option for covered files. Builds adapt ASIOInt32 in generated headers. No ASIO SDK archive or device driver in this tree. The three interface headers and their applicable notices are in deps/asio. |
| NeuralAmpModelerCore | Steven Atkinson, a17870c3b0dfc0a3a49dc053d6f34d6bd2e7a018 | MIT. Keep KKG/licenses/NAMCore.txt. Required sources are under deps/nam. Eigen primarily MPL 2.0 with file exceptions, nlohmann JSON MIT. See Eigen-COPYING and nlohmann-json notices. |
| TinySoundFont | v0.9 vendored DAW/vendor/tsf.h | MIT. Keep TinySoundFont.txt. |
| FluidR3 GM | 3.1 from Debian 3.1-5.3, unmodified SF2 | MIT notice and contributor list in FluidR3.txt. Hash and origin in Instruments.txt. |
| Factory WAV | KKS Factory 01, 200 original synthesized samples | Owner-created, see DAW/Sample-Licensing.txt and Factory-SHA256.txt. See COPYRIGHT.md. |
| Acoustic recordings | 360 transformed FLAC files and manifest | MuldjordKit 1.0, DRSKit 1.0 and Naked Drums under CC BY 4.0. Big Rusty Drums 1.100 and Frankensnare 2.100 under CC0 1.0. Keep KKD/notices/Attribution.txt and five license files. Full credit, modifications, links and microphone mapping there and in bank/manifest.json. |
| Fonts | Russo One, Chakra Petch and KKG display families listed with upstream hashes in KKG/licenses/Notices.txt | SIL OFL notices accompany each family. Preserve notices and reserved names. |
| Non-brand creative assets | Original KingKStudio contributions | AGPL-3.0-only to the extent of contributor rights. See COPYRIGHT.md. |
| Installer | Inno Setup by Jordan Russell and Martijn Laan | Inno Setup license in DAW/notices/InnoSetup.txt. |

## Provenance
The kit and microphone PNGs match the original generation outputs byte for byte. Embedded provenance identifies ChatGPT and OpenAI Media Service. They are AI-generated. No exclusive rights over similar outputs are claimed. See https://openai.com/policies/terms-of-use/. The Crown mark was supplied by the owner. The mark and derived icons are reserved and subject to TRADEMARKS.md. Original presets and grooves are supplied as program data. Names used for identification do not imply endorsement.

The public guitar build uses procedurally drawn materials and contains none of the legacy amplifier, cabinet or logo JPEGs. Model filenames retained for local compatibility are references only. No third-party NAM models, external cabinet impulse responses, commercial plug-ins, private libraries, recordings, ASIO drivers or protected drum containers are supplied.

## Matching source
The source archive includes JUCE modules and build support for this target, the NAM inference library and required headers, and the ASIO interface headers under the GPLv3 option. See deps/juce/LICENSE.md, deps/juce/modules/juce_audio_processors/format_types/VST3_SDK/LICENSE.txt, deps/asio/LICENSE.txt and deps/nam/LICENSE. Unused AAX and AudioUnit SDK directories are omitted. The build script makes the Windows ASIO integer typedef adjustment at configure time. The source of the substituted guitar artwork is in KKG/Source/PluginProcessor.cpp. The complete GPLv3 and AGPLv3 texts are installed in Notices/DAW.

## Bundled mda VST3 component
See MDA-LICENSE.txt for Paul Kellett and Steinberg MIT notices and pinned upstream revisions. The component uses the Microsoft x64 VC++ runtime. OGG uses the existing JUCE codec module and its Xiph notices.

## Additional Windows x64 components

FST 0.177.0, GPL-3.0-or-later, from https://deb.debian.org/debian/pool/main/f/fst/fst_0.177.0.orig.tar.bz2. Host compatibility headers with fixed MSVC backing storage for key names and eight inline speaker slots. See deps/fst for source and license. No proprietary VST2 SDK is included.

DISTRHO Kars 1.1.0, Windows x64 VST2, Filipe Coelho, based on karplong by Chris Cannam. ISC license. DPF uses ISC and the Xaymar compatibility header uses BSD-3-Clause. See Kars/notices for notices and Kars/DPF-Plugins-1.7 for source and build files. No separate artwork or preset banks. The macOS pugl.mm symlink is materialized as its target pugl.cpp.
Binary source https://github.com/DISTRHO/DPF-Plugins/releases/download/v1.7/DPF-Plugins-v1.7-win64.zip
Source https://github.com/DISTRHO/DPF-Plugins/tree/v1.7
Kars-vst.dll SHA256 39917bef20c3a1b854cf382b2b537f4f13047c57f3f5c6d20452fe622aee3eed
Other external catalog entries link to publisher downloads. No rights to redistribute those binaries are granted by this package.

## Crown additions
FreePats Electric Guitar FSBS (direct), 2022-09-11, and Finger Bass YR, 2019-09-30, bass samples by Andrea Biasior with FreePats integration edits. Both are CC0 1.0. See https://freepats.zenvoid.org/ and the original README.txt, LICENSE.txt and SFZ mappings beside each bank in KingKStudio DAW/Strings. The source archive includes the same files under Strings. KingKStudio supplies the playback mappings and performance MIDI. No manufacturer endorsement is implied.

## LAME

LAME 3.100 is a separate command-line encoder under the GNU Library General Public License v2. Its license and corresponding source accompany Media/LAME-3.100-x64 in the source archive and the installed LAME folder. See Media.md for provenance.
