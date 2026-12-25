"""Prepare lossless installer payloads. Requires numpy and soundfile on the build PC."""
import argparse, hashlib, io, json, struct
from pathlib import Path
import numpy as np
import soundfile as sf

def digest(path):
 h=hashlib.sha256()
 with path.open("rb") as f:
  while b:=f.read(1024*1024): h.update(b)
 return h.hexdigest()

def main():
 a=argparse.ArgumentParser()
 a.add_argument("--bank",type=Path,required=True)
 a.add_argument("--stage",type=Path,required=True)
 a.add_argument("--inventory",type=Path,required=True)
 args=a.parse_args()
 if args.stage.exists() or args.inventory.exists():raise SystemExit("Output already exists")
 args.stage.mkdir(parents=True)
 rows=[];stems=[]
 for p in sorted((args.bank/"MuldjordProduction").glob("Profile-*/*.kkdp")):
  raw=p.read_bytes();h=struct.unpack("<8i",raw[:32]);frames=h[3]
  if h[0]!=0x50444b4b or h[1]!=1 or h[2]!=44100 or h[6]!=6 or len(raw)!=32+frames*18:
   raise ValueError("Invalid stem "+str(p))
  b=np.frombuffer(raw,dtype=np.uint8,offset=32).reshape(-1,3)
  v=b[:,0].astype(np.int32)|(b[:,1].astype(np.int32)<<8)|(b[:,2].astype(np.int32)<<16)
  v=((v^0x800000)-0x800000).reshape(frames,6)
  stream=io.BytesIO()
  sf.write(stream,(v.astype(np.int64)<<8).astype(np.int32),44100,format="FLAC",subtype="PCM_24")
  stream.seek(0);decoded,rate=sf.read(stream,dtype="int32",always_2d=True)
  if rate!=44100 or not np.array_equal(decoded>>8,v):raise ValueError("PCM mismatch "+str(p))
  rel=p.relative_to(args.bank/"MuldjordProduction")
  dest=(args.stage/rel).with_suffix(".kkdf");dest.parent.mkdir(parents=True,exist_ok=True)
  dest.write_bytes(raw[:32]+stream.getvalue())
  sha=hashlib.sha256(raw).hexdigest()
  stems.append(rel.as_posix()+"\t"+sha)
 for folder in ("MuldjordKit3","MuldjordProduction"):
  for p in sorted((args.bank/folder).rglob("*")):
   if p.is_file():rows.append(dict(path=p.relative_to(args.bank).as_posix(),size=p.stat().st_size,sha256=digest(p)))
 if not stems:raise ValueError("No stems")
 (args.stage/"manifest.tsv").write_text("\n".join(stems)+"\n",encoding="utf-8")
 args.inventory.write_text(json.dumps(rows,separators=(",",":")),encoding="utf-8")
 print("Verified",len(stems),"stems and",len(rows),"factory assets")

if __name__=="__main__":main()
