from pathlib import Path as P
import numpy as np,soundfile as sf,zipfile,io,hashlib,re,json
out=P('bank');out.mkdir(exist_ok=True)
meta=[];aud=[]
def save(i,j,z,files,limit):
 prev=None;data=[];rate=0
 for group in files:
  if not group:data.append(None);continue
  a=[]
  for path in group:
   x,sr=sf.read(io.BytesIO(z.read(path)),dtype='float32',always_2d=True)
   if rate:assert rate==sr
   rate=sr;a.append(x)
  y=np.concatenate(a,axis=1)
  if y.shape[1]==1:y=np.repeat(y,2,axis=1)
  data.append(y[:,:2])
 n=min(int(rate*limit),min(len(x) for x in data if x is not None))
 peak=max(np.max(np.abs(x[:n])) for x in data if x is not None)
 size=min(n//3,int(rate*.12))
 sig=0
 for m,x in enumerate(data):
  if x is None:continue
  x=x[:n].copy();x*=.8/max(.00001,peak);x[-size:]*=np.linspace(1,0,size)[:,None]
  name=f'{i}-{j}-{m}.flac'
  sf.write(out/name,x,rate,subtype='PCM_16')
  sig=sig+x*[1,.75,.36][m]
  meta.append(dict(file=name,sha256=hashlib.sha256((out/name).read_bytes()).hexdigest(),source=z.filename,recording=files[m],sampleRate=rate,frames=n))
 if j==5:aud.append((i,sig,rate))
def archive(d):
 z=zipfile.ZipFile(d+'.zip')
 name=next(n for n in z.namelist() if n.lower().endswith('license'))
 P('notices',d+'-license.txt').write_bytes(z.read(name))
 return z
for d,parts in [('metal',[(0,'KdrumR'),(1,'KdrumL'),(2,'Snare'),(5,'HihatClosed'),(7,'HihatOpen'),(9,'Tom1'),(10,'Tom2'),(11,'Tom3'),(12,'Tom4'),(14,'CrashL'),(15,'CrashR'),(16,'RideR'),(17,'RideRBell'),(18,'China')]),('drs',[(6,'Hihat_semi_open'),(8,'Hihat_foot'),(13,'Tom3'),(21,'Snare')])]:
 z=archive(d)
 for i,part in parts:
  mic='Hihat' if i in [5,6,7,8] else 'Snare_top' if i in [2,21] else 'RideR' if i in [16,17] else None if i in [14,15,18] else part
  names=[n for n in z.namelist() if '/'+part+'/' in n and n.endswith('-OHL.flac')]
  def path(n,k):return n[:-8]+k+'.flac'
  def power(n):
   x,sr=sf.read(io.BytesIO(z.read(path(n,mic or 'OHL'))),frames=12000)
   return np.mean(x*x)
  names.sort(key=power);print(i,part,len(names),flush=True)
  assert len(names)>=6
  for j,k in enumerate(np.rint(np.linspace(0,len(names)-1,6)).astype(int)):
   n=names[k]
   save(i,j,z,[[path(n,mic)] if mic else [],[n,path(n,'OHR')],[path(n,'AmbL'),path(n,'AmbR')]],1.15 if i<2 else .85 if i in [5,8] else 4.6 if 14<=i<=18 else 2.25)
for i,d,part in [(3,'frank','14a_rimshot'),(4,'rust','sidestick')]:
 z=archive(d)
 for j in range(6):
  n=next(n for n in z.namelist() if '/'+part+'/top/' in n and n.endswith(f'vl{[1,2,4 if i==4 else 3][j//2]}_rr{1+j%2}.flac'))
  save(i,j,z,[[n],[n.replace('/top/','/oh/')],[]],2)
z=archive('naked')
def lookup(k,j):
 txt=z.read(next(n for n in z.namelist() if n.endswith('/'+k+'.txt'))).decode()
 code=re.findall(r'CODE_\d+ (\w+)',txt)[j]
 return next(n for n in z.namelist() if n.endswith('-'+code+'.flac'))
for j in range(6):
 v=[0,2,4,1,3,5][j]
 save(19,j,z,[[],[lookup('8T96',v)],[lookup('G73D',v)]],3.5)
 v=[0,5,2,7,4,9][j]
 save(20,j,z,[[lookup(k,v)] for k in ['TEQT','H05H','J072']],1.35)
(out/'manifest.json').write_text(json.dumps(meta,indent=1))
print(len(meta),sum(f.stat().st_size for f in out.glob('*.flac')))
