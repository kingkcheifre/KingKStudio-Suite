"""Original KKS Factory 01. Python 3 and NumPy 2.1.3. No media inputs."""
from pathlib import Path
import wave,hashlib
import numpy as np
root=Path(__file__).resolve().parent/'KKS Factory 01'
sr=44100
rng=np.random.default_rng(4081)
pi=np.pi
bank={}
manifest=[]
groups=['Kicks','Snares','Claps','Hi-hats','Cymbals','Percussion','808s','Bass','Sound FX','Instrument One-shots','Loops']
styles=[
'Punch Velvet Knock Sub',
'Maple Wire Snap Arena',
'Cluster Palm Room Stack',
'Closed Pedal Loose Open',
'Splash Ride Crash Bell',
'Tom Wood Rim Shaker',
'Pure Drive Glide Short',
'Pluck Rubber Reese Pulse',
'Lift Dive Laser Static',
'Chime Keys Mallet String',
'Pocket Break HalfTime Shuffle']
notes=['C','Eb','F','G']
def write(group,name,x):
    x=x-np.mean(x)
    x*=np.minimum(1,np.arange(len(x))/24)*np.minimum(1,np.arange(len(x))[::-1]/300)
    x*=.82/max(abs(x))
    assert np.isfinite(x).all() and np.std(x)>.012
    path=root/group/(name+'.wav')
    path.parent.mkdir(exist_ok=True,parents=True)
    pcm=np.round(x*32767).astype('<i2').tobytes()
    with wave.open(str(path),'wb') as f:
        f.setparams((1,2,sr,0,'NONE','not compressed'))
        f.writeframes(pcm)
    with wave.open(str(path)) as f: assert f.readframes(f.getnframes())==pcm
    manifest.append(hashlib.sha256(path.read_bytes()).hexdigest()+'  '+path.relative_to(root).as_posix())
    return x
for g,group in enumerate(groups):
    for i in range(16):
        k,v=divmod(i,4)
        title=styles[g].split()[k]
        freq=32.7032*2**([0,3,5,7][v]/12)
        name=title+' '+['Kick','Snare','Clap','Hat','Cymbal','Perc','808','Bass','FX','Tone','Beat'][g]
        name+=' '+(notes[v]+str([1,2,4][{6:0,7:1,9:2}[g]]) if g in (6,7,9) else str(v+1).zfill(2))
        duration=[.74,.7,.56,[.13,.22,.45,.86][k],1.65,.55,1.65,1.,1.2,1.3,1][g]
        t=np.arange(round(sr*duration))/sr
        def env(d):return np.exp(-t/d)
        def tone(f):return np.sin(2*pi*f*t)
        def sweep(f,a,d):return np.sin(2*pi*(f*t+a*d*(1-env(d))))
        noise=rng.normal(size=len(t))
        bright=np.diff(noise,prepend=0)*.46
        if g==0:
            x=np.tanh((1.4+.35*k)*sweep(58-5*k+v*2,100+v*43,.015+k*.004))*env(.084+k*.033)+(.24+.12*v)*noise*env(.004)
        elif g==1:
            f=144+25*v+12*k
            x=(sweep(f,82,.016)+.45*tone(f*1.52))*env(.05+.011*k)+(.36+.1*k)*noise*env(.072+.018*v)+bright*env(.027)
        elif g==2:
            bursts=sum(np.exp(-np.maximum(t-a,0)/.007)*(t>=a) for a in np.arange(3+k)*(.008+v*.0015))
            x=(noise+.5*np.roll(noise,4+v))*bursts+bright*env(.055+.014*k)
        elif g in (3,4):
            f=330+v*43+37*k
            metal=sum(np.sign(tone(f*r)) for r in (1,1.45,1.94,2.37,3.18,4.23))
            shell=np.diff(metal,prepend=0)
            decay=([.022,.042,.09,.18][k] if g==3 else [.21,.36,.42,.31][k])*(.8+.1*v)
            x=(bright+.32*shell)*env(decay)+(.1 if g==3 else .35)*tone(f*6.23)*env(decay*.72)
        elif g==5:
            f=125+v*33
            x=[sweep(f,110,.022)*env(.095),tone(f*4)*env(.039)+.52*tone(6.5*f)*env(.021),tone(8*f)*env(.017)+noise*env(.011),bright*env(.071)*(1-env(.015))][k]
        elif g==6:
            x=np.tanh((1.1+1.3*k)*sweep(freq,32 if k==2 else 76,.112 if k==2 else .018))*env(.24 if k==3 else .46)
        elif g==7:
            f=freq*2
            x=[tone(f)+tone(f*2)*env(.07),sweep(f,1.5*f,.04),tone(f*.99)+tone(f*1.01)+.4*tone(f*3),np.tanh(tone(f)*3)+tone(f*2)*.2][k]*env(.14+k*.05)
        elif g==8:
            a=210+v*63
            x=[np.sin(2*pi*(a*t+600*t*t))*t*t+bright*t**3*.4,sweep(50,a*6,.24)*env(.24),sweep(100,a*8,.045)*env(.105),noise*np.maximum(tone(6+v*3),0)*env(.33)][k]
        elif g==9:
            f=freq*8
            x=sum(tone(f*r)*env(.35/(1+.36*j))/(1+j*.42) for j,r in enumerate([(1,2.73,4.33,6.17),(1,2,3,4),(1,4.02,7.3),(1,1.006,2,3,4,5)][k]))
        else:
            bpm=[80,100,120,150][v]
            name=title+' Beat '+str(bpm)+' BPM'
            x=np.zeros(round(sr*240/bpm))
            for step in range(16):
                pos=round((step+(.14 if k==3 and step%2 else 0))*len(x)/16)
                for sound,level in [(0,1 if step in [[0,7,10],[0,3,7,11,14],[0,6,13],[0,5,10]][k] else 0),(1,.64 if step in ([8] if k==2 else [4,12]) else 0),(3,.19 if step%2==0 else .08*(k%2))]:
                    data=bank[sound,i]
                    np.add.at(x,(pos+np.arange(len(data)))%len(x),data*level)
        bank[g,i]=write(group,name,x)
for k,key in enumerate(notes):
    hz=130.81278*2**([0,3,5,7][k]/12)
    for j,title in enumerate(['Glass Keys','Reed Stack','Dusk Pluck','Orbit Lead']):
        t=np.arange(sr*2)/sr
        voice=sum(np.sin(2*pi*hz*t*(h+.002*j)+.42*j*np.sin(2*pi*hz*t))*np.exp(-t*(h+j)*.65)/h for h in [[1,3,8],[1,2,3,4],[1,2,5,7],[1,2,3,5,6]][j])
        write('Synth One-shots',title+' '+key,voice*(1-np.exp(-t*140)))
    for bpm in [90,120]:
        t=np.arange(round(sr*240/bpm))/sr
        x=np.zeros_like(t)
        for step,semi in enumerate([0,7,12,15,10,7,3,7]):
            u=(t-step*30/bpm)%(240/bpm)
            freq=hz*2**(semi/12)
            x+=np.sin(2*pi*freq*u+.9*np.sin(4*pi*freq*u))*np.exp(-u*8)*(1-np.exp(-u*260))
        write('Loops','Twilight Arp '+key+' minor '+str(bpm)+' BPM',x)
assert len({s.split()[0] for s in manifest})==200
(root.parent/'Factory-SHA256.txt').write_bytes(('\n'.join(manifest)+'\n').encode())
print(len(manifest),'unique verified files')
