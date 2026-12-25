"""Import the official CrocellKit 1.1 archive into KKD/bank without changing audio."""
import argparse, hashlib, json, zipfile, xml.etree.ElementTree as ET
from pathlib import Path

parser=argparse.ArgumentParser()
parser.add_argument('archive',type=Path,help='Official CrocellKit1_1.zip')
args=parser.parse_args()
root=Path(__file__).resolve().parent/'bank'/'CrocellKit'
if root.exists():raise SystemExit('Destination exists; preserve it and verify its integrity first.')
with args.archive.open('rb') as f: digest=hashlib.file_digest(f,'sha256').hexdigest()
with zipfile.ZipFile(args.archive) as z:
    items=[x for x in z.infolist() if not x.is_dir()]
    if sum(x.file_size for x in items)!=9016575637:raise SystemExit('Unexpected archive size')
    for x in items:
        if not (root/x.filename).resolve().is_relative_to(root.resolve()) or ':' in x.filename or '\\' in x.filename:
            raise SystemExit('Unsafe archive entry')
    manifest=[]
    for x in items:
        out=root/x.filename;out.parent.mkdir(parents=True,exist_ok=True);h=hashlib.sha256()
        with z.open(x) as src,out.open('xb') as dst:
            while b:=src.read(1024*1024):dst.write(b);h.update(b)
        manifest.append({'path':x.filename,'bytes':x.file_size,'sha256':h.hexdigest(),'crc32':f'{x.CRC:08x}'})
(root/'integrity.json').write_text(json.dumps({'url':'https://drumgizmo.org/kits/CrocellKit/CrocellKit1_1.zip','archiveSha256':digest,'files':manifest},indent=2),encoding='utf-8')
kit=root/'CrocellKit'
channels=['AmbLeft','AmbRight','Hihat','KDrumInside','KDrumOutside','OHLeft','OHRight','Ride','SnareBottom','SnareTop','Tom1','Tom2','FTom1','FTom2','OHCenter']
instruments=[]
for m in ET.parse(kit/'Midimap_full.xml').getroot().findall('map'):
    name=m.attrib['instr'];takes=[]
    for s in ET.parse(kit/name/(name+'.xml')).getroot().findall('./samples/sample'):
        files=s.findall('audiofile');mapping={f.attrib['channel']:int(f.attrib['filechannel'])-1 for f in files}
        paths={f.attrib['file'] for f in files}
        if len(paths)!=1 or set(mapping)!=set(channels) or sorted(mapping.values())!=list(range(15)):
            raise SystemExit('Unexpected microphone mapping')
        file=kit/name/paths.pop()
        if not file.is_file():raise SystemExit('Missing recording')
        takes.append({'file':file.relative_to(root).as_posix(),'power':float(s.attrib['power']),'channels':[mapping[c] for c in channels]})
    takes.sort(key=lambda t:t['power']);instruments.append({'note':int(m.attrib['note']),'name':name,'takes':takes})
(root/'index.json').write_text(json.dumps({'instruments':instruments},separators=(',',':')),encoding='utf-8')
print('CrocellKit imported')
