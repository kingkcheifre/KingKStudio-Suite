"""Stage the documented Naked Drums Splash 1 microphone recordings."""
import hashlib
import json
from pathlib import Path
import re
import sys
import zipfile

archive, bank = map(Path, sys.argv[1:3])
expected = "78201a1a9a7ba3596d49e2bfa88b76ed827ca5cdc95026666b6f88cd5100610b"
with archive.open("rb") as stream:
    digest = hashlib.file_digest(stream, "sha256").hexdigest()
if digest != expected:
    raise SystemExit("Unexpected Naked Drums source archive")
out = bank / "NakedSplash"
out.mkdir(exist_ok=False)
records = []
with zipfile.ZipFile(archive) as source:
    names = source.namelist()
    for mic, definition in enumerate(("G1IU", "8T96", "G73D")):
        path = next(n for n in names if n.endswith("/Data/file/" + definition + ".txt"))
        text = source.read(path).decode("utf-8-sig")
        codes = dict(re.findall(r"#define \$CODE_(\d+) (\w+)", text))
        if len(codes) != 20:
            raise SystemExit("Incomplete microphone definition")
        for rr in range(10):
            for velocity in range(2):
                code = codes[f"{2*rr+velocity+1:02d}"]
                original = next(n for n in names if n.endswith("-" + code + ".flac"))
                expected_prefix = ("TopOne_", "OH_", "CloseRoom_")[mic]
                if not Path(original).name.startswith(expected_prefix):
                    raise SystemExit("Unexpected microphone source")
                data = source.read(original)
                filename = f"{velocity}-{rr}-{mic}.flac"
                (out / filename).write_bytes(data)
                records.append(dict(file=filename, source=original,
                                    sha256=hashlib.sha256(data).hexdigest()))
(out / "manifest.json").write_text(json.dumps(dict(
    title="Naked Drums Splash 1", author="Wilkinson Audio",
    conversion="kinwie", license="CC BY 4.0",
    source="https://github.com/sfzinstruments/WilkinsonAudio.NakedDrums",
    archiveSha256=digest, recordings=records), indent=2), encoding="utf-8")
print(f"Staged {len(records)} original microphone files")
