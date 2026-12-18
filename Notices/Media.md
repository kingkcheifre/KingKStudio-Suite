# Media and rights • KingKStudio 2.0.2

The original suite code, scripts, presets, arrangements and original non-brand art are offered under AGPL-3.0-only to the extent rights exist and are held by contributors. The owner confirmed permission for these contributions, including all five images and their inputs. See COPYRIGHT.md, TRADEMARKS.md, THIRD-PARTY-NOTICES.md and Content.csv. Other works keep their own terms. The inclusion of a separate sound bank or font does not transfer ownership or relicense it as application code.

## Visual material

The following five PNGs carry OpenAI / ChatGPT generation metadata. This describes generation, not exclusive authorship or an endorsement. No exclusive claim is made to machine-generated elements lacking copyright protection.

- branding/Crown.png is the project owner's supplied logo. DAW/assets/KKS.png uses the same bytes. The name, logo and associated branding remain subject to the trademark notice. The owner authorizes inclusion with the official suite. The software licence does not grant endorsement or rights to use these as marks for a different product.
- DAW/assets/CrownBodies.png contains three generated textures informed by the owner's blue six-string guitar, green seven-string guitar and sunburst four-string bass references. The originals are not packaged. The renderer draws configuration-specific hardware, strings and performance overlays.
- KKG/Hardware.png is the generated amp and pedal hardware atlas for the KingKGuitar interface.
- KKD/assets/kit.png is the generated kit illustration for the interactive drum view.
- KKV/assets/mic.png is the generated microphone illustration for KingKVox.
- Product icons include project-drawn geometric marks. See DAW/icon.ps1, KKD/icon.ps1, KKG/tools/icon.ps1 and KKV/icon.ps1. Keep the supplied logo files when building this version. Re-running the DAW icon generator also writes a different KKS.png.

## Sound sources

- DAW/Factory.py and DAW/Expansion.ps1 generated 200 and 16 WAVs respectively. SampleManifest.json covers these and 12 original MIDI sequences. MIDI/ adds ten original Crown phrases. Project mapping data in Strings/*/regions.txt is separate from the recordings.
- The two FreePats banks retain CC0 1.0. See the supplied README, SFZ and licence beside each bank. Electric Guitar FSBS Direct (2022-09-11) and Finger Bass YR (2019-09-30, samples by Andrea Biasior and FreePats edits). https://freepats.zenvoid.org/ElectricGuitar/clean-electric-guitar.html and https://freepats.zenvoid.org/ElectricGuitar/clean-electric-bass.html
- FluidR3 GM 3.1 retains MIT terms. Keep DAW/FluidR3.txt, including contributor credits. TinySoundFont is separate MIT-licensed playback code.
- KKD/Attribution.txt and its five licences accompany 360 converted recordings. MuldjordKit, DRSKit and Naked Drums account for 336 CC BY 4.0 recordings. The remaining 24 from Big Rusty Drums and Frankensnare are CC0. The bank manifest identifies the original files. Preserve credit, licence information and descriptions of changes when sharing covered material. No additional restrictions are imposed. CC BY may require attribution in music incorporating that material. See https://creativecommons.org/licenses/by/4.0/
- Software licensing does not automatically apply to every exported song. Check the rights in the material used. No rights are granted in external models, commercial recordings, third-party downloads or user-imported libraries.

## Dependencies

Keep all 21 font notices under KKG, including the two shared DAW families, under SIL OFL 1.1. See KKG/Notices.txt for upstream font revisions and hashes. Preserve applicable reserved names.
This software is based in part on the work of the Independent JPEG Group.
Unicode 16 tables in the HarfBuzz sources include Unicode data. See DAW/Unicode.txt (Unicode Licence v3, from https://github.com/unicode-org/unicodetools/blob/main/LICENSE).
Eigen covered sources including the KissFFT-derived implementation credited to Mark Borgerding are supplied in deps/nam/Dependencies/eigen in the corresponding source package. Retain the file notices. This product includes software developed by the University of Chicago, as Operator of Argonne National Laboratory.
See DAW, KKD, KKG, KKV, FST, Kars and MDA-LICENSE.txt for additional terms. GPLv3 parts remain GPLv3 under the combined-work provisions. Unmodified recordings and software are not necessarily subject to the same licence.
