# Factory component packaging

The Muldjord component is versioned independently of the DAW. Prepare it with
Prepare-Muldjord.py using the local numpy and soundfile build dependencies.
The tool writes a separate stage and a SHA-256 inventory. It preserves the
original six-channel, 24-bit production stems and checks each FLAC round trip.

Set KKS_REPO to the repository, KKS_FLAC_STAGE to the prepared stage and
KKS_ASSET_TOOL to the built KKDAssetTool.exe. Compile Factory-Muldjord.iss with
the existing Inno Setup compiler. The installer restores and verifies the
original mapped stem format before the DAW is started. No decoding occurs on
the audio thread. The 16-channel float source WAVs remain unchanged.

Add the component's version, download hashes, asset inventory and space
requirements to the online setup manifest. Unchanged installed files are
verified and reused. A differing existing factory file is left untouched and
reported for manual resolution. Optional libraries are managed separately by
Expand Your Studio.
