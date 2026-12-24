"""Validate and stage the official full kit without modifying existing banks."""
import argparse
import hashlib
import json
import math
from pathlib import Path
import shutil
import struct
import tempfile
import xml.etree.ElementTree as ET
import zipfile

KIT = "MuldjordKit3"
SOURCE = "https://drumgizmo.org/kits/MuldjordKit/MuldjordKit3.zip"
SHA256 = "db94f910913185ee17c5abb77d285a27476dee979db0ccebdc7ed68404514c96"
MD5 = "8a66a3e90bbf15687b2d34fd355024f2"
CHANNELS = "AmbL AmbR Hihat KdrumL KdrumR OHL OHR RideL RideR Snare_bottom Snare_top Tom1 Tom2 Tom3 Tom4 Trigger".split()


def require(condition, message):
    if not condition:
        raise ValueError(message)


def inspect_wave(path):
    with path.open("rb") as stream:
        magic, size, kind = struct.unpack("<4sI4s", stream.read(12))
        require((magic, kind, size + 8) == (b"RIFF", b"WAVE", path.stat().st_size), path)
        valid = False
        while stream.tell() < size + 8:
            tag, length = struct.unpack("<4sI", stream.read(8))
            offset = stream.tell()
            require(offset + length <= size + 8, path)
            if tag == b"fmt ":
                fmt = struct.unpack("<HHIIHH", stream.read(16))
                valid = fmt == (3, 16, 44100, 44100 * 64, 64, 32)
            if tag == b"data":
                require(valid and length >= 128 and length % 64 == 0, path)
                return offset, length // 64
            stream.seek(offset + length + length % 2)
    raise ValueError(path)


def index(folder):
    kit = ET.parse(folder / (KIT + ".xml"))
    channels = [c.attrib["name"] for c in kit.findall("channels/channel")]
    require(channels == CHANNELS, channels)
    midi = {m.attrib["instr"]: int(m.attrib["note"])
            for m in ET.parse(folder / "Midimap.xml").findall("map")}
    instruments = {}
    used = set()
    for entry in kit.findall("instruments/instrument"):
        name = entry.attrib["name"]
        xml = folder / entry.attrib["file"]
        takes = []
        for sample in ET.parse(xml).findall("samples/sample"):
            refs = sample.findall("audiofile")
            files = {r.attrib["file"] for r in refs}
            order = {int(r.attrib["filechannel"]): r.attrib["channel"] for r in refs}
            require(len(files) == 1 and order == dict(enumerate(channels, 1)), sample.attrib)
            wave = xml.parent / files.pop()
            power = float(sample.attrib["power"])
            require(math.isfinite(power) and power >= 0 and wave not in used, wave)
            used.add(wave)
            offset, frames = inspect_wave(wave)
            takes.append(dict(file=wave.relative_to(folder).as_posix(), power=power,
                              offset=offset, frames=frames))
        require(takes and name not in instruments, name)
        instruments[name] = dict(note=midi[name], takes=sorted(takes, key=lambda t: t["power"]))
    require(len(midi) == len(set(midi.values())) == 17 and midi.keys() == instruments.keys(), midi)
    require(used == set(folder.rglob("*.wav")), "Unindexed recordings")
    return dict(source=SOURCE, channels=channels, rate=44100, instruments=instruments)


def prepare(archive, parent):
    target = parent / KIT
    if target.exists():
        raise FileExistsError(target)
    md5 = hashlib.md5(usedforsecurity=False)
    sha = hashlib.sha256()
    with archive.open("rb") as data:
        while block := data.read(1024 * 1024):
            md5.update(block)
            sha.update(block)
        require(sha.hexdigest() == SHA256 and md5.hexdigest() == MD5, "Does not match DrumGizmo's published v3 checksum")
        parent.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=parent) as work:
            with zipfile.ZipFile(data) as bank:
                bank.extractall(work)
            folder = Path(work) / KIT
            manifest = index(folder)
            manifest["sha256"] = sha.hexdigest()
            for notice in ("MuldjordKit3.txt", "metal-license.txt"):
                shutil.copyfile(Path(__file__).parent / "notices" / notice, folder / notice)
            (folder / "index.json").write_text(json.dumps(manifest, indent=2), encoding="utf8")
            folder.rename(target)
    print(sha.hexdigest(), target)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("parent", type=Path)
    args = parser.parse_args()
    prepare(args.archive, args.parent)
