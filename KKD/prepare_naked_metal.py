"""Extract aligned original Naked Drums mic takes for KKD production shells."""
import hashlib,json,re,sys,zipfile,io
from pathlib import Path
import soundfile as sf
archive,out=map(Path,sys.argv[1:3])
with archive.open('rb') as f: digest=hashlib.file_digest(f,'sha256').hexdigest()
assert digest=='78201a1a9a7ba3596d49e2bfa88b76ed827ca5cdc95026666b6f88cd5100610b'
z=zipfile.ZipFile(archive);names=z.namelist()
def readpart(folder,name):
    return z.read(next(n for n in names if n.endswith('/Data/'+folder+'/'+name+'.txt'))).decode('utf-8-sig')
def definition(group,key=None):
    t=readpart('group',group)
    if key:
        t=next(g for g in t.split('<group>')[1:] if 'key=$KEY_'+key+'\n' in g.replace('\r',''))
    return re.search(r'Data/file/(\w+)\.txt',t)[1]
parts={0:['kick_sub','kick_oh','kick_cr'],2:['snare_top1','snare_oh','snare_cr']}
for i,id in enumerate([9,10,11,13],1):
    parts[id]=[f'tom{i}_di',f'tom{i}_oh',f'tom{i}_cr']
out.mkdir(parents=True,exist_ok=False); manifest=[]
for id,groups in parts.items():
    defs=[]
    for group in groups:
        code=definition(group,'SNR1' if id==2 else None)
        t=readpart('file',code)
        codes=dict(re.findall(r'#define \$CODE_(\d+) (\w+)',t))
        layers=len(re.findall(r'#define \$VEL\d+ ',t))
        assert layers in (3,5) and len(codes)==layers*10,(group,layers,len(codes))
        defs.append((codes,layers))
    for v,vel in enumerate((0,1,2)):
        for rr,take in enumerate((0,3,6,9)):
            for mic,(codes,layers) in enumerate(defs):
                layer=round(vel*(layers-1)/2)
                code=codes[f'{take*layers+layer+1:02d}']
                src=next(n for n in names if n.endswith('-'+code+'.flac'))
                data=z.read(src); info=sf.info(io.BytesIO(data));assert info.samplerate==44100
                dest=f'{id}-{v}-{rr}-{mic}.flac';(out/dest).write_bytes(data)
                manifest.append(dict(file=dest,source=src,sha256=hashlib.sha256(data).hexdigest()))
(out/'manifest.json').write_text(json.dumps(dict(source='https://github.com/sfzinstruments/WilkinsonAudio.NakedDrums',author='Wilkinson Audio',conversion='kinwie',license='CC BY 4.0',archiveSha256=digest,recordings=manifest),indent=2),encoding='utf-8')
print('Extracted',len(manifest),'original microphone recordings')
