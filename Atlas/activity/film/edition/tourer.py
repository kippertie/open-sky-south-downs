"""G-CHIG in the simulator, from rolling on power to ridge soaring."""
from pathlib import Path
import argparse, tempfile
import numpy as np
from scipy.io import wavfile
from sound import RATE,level
from assemble import notes,encode,validate,check_camera,WIDTHS
from story import HERE,Cut,FPS,scan
from cards import HEADER,timing

TITLE='Open Sky – G-CHIG – First flight'
NAME='Open Sky - G-CHIG - First flight'
# Start of each corresponding sound take in Tests/FilmSound.mm and
# perspective gain. The cockpit and outside tracks share a simulation.
SOUND={
    'IGRollHero':(25,-1.,'G-CHIG at Lasham'),
    'Depart':(0,-.5,'Opening the engine panel'),
    'IGRollLift':(25,-1.,'Leaving the runway'),
    'IGRollRear':(25,-1.,'Climbing away'),
    'IGClimb':(76,-1.8,'Over Hampshire'),
    'IGStop':(50,-.8,'Shutting down'),
    'IGStopAway':(76,-.4,'Feathered propeller coming to rest'),
    'IGSailLine':(124,1.2,'Soaring the South Downs'),
    'IGSailRidge':(102,1.1,'Into the Black Mountains'),
    'IGSailBank':(124,1.2,'Along the ridge'),
    'IGSailIsland':(124,1.2,'Last light on West Wight'),
}

def sequence(rows):
    at=0
    cuts=[]
    assert set(SOUND)==set(rows)
    for name,(_,_,title) in SOUND.items():
        reel,start,n,_=rows[name]
        cuts.append(Cut(name,title,at,n,reel,start,0))
        at+=n
    return cuts

def dub(path,rows,cuts,out):
    tracks=np.fromfile(path,dtype='<f4').reshape(-1,2)
    assert tracks.shape==(RATE*146,2) and np.isfinite(tracks).all()
    samples=RATE//FPS
    mix=np.zeros(((cuts[-1].clock+cuts[-1].length)*samples,2),np.float32)
    # Join on sample boundaries. The two exterior views of rotation are
    # parts of a continuous take, including the wheels leaving the ground.
    for j,c in enumerate(cuts):
        offset,gain,_=SOUND[c.label]
        info=rows[c.label][3].split()
        first=offset+float(info[10])-float(info[12])*.5+c.trim/FPS
        before=round(.14*RATE) if j and c.label!='IGRollRear' else 0
        after=round(.14*RATE) if j+1<len(cuts) and c.label!='IGRollLift' else 0
        start=c.clock*samples-before
        idx=round(first*RATE)-before
        size=c.length*samples+before+after
        assert offset*RATE<=idx<=len(tracks)-size
        env=np.ones(size,np.float32)
        if before:env[:2*before]=np.sin(np.linspace(0.,np.pi/2.,2*before,dtype=np.float32))
        if after:env[-2*after:]=np.cos(np.linspace(0.,np.pi/2.,2*after,dtype=np.float32))
        if c.label=='IGStopAway':
            # Let the airflow come back as the chase camera approaches
            # the aircraft. The last few revolutions stay audible.
            t=np.arange(size,dtype=np.float32)/RATE
            z=np.clip((t-2.35)/6.,0.,1.)
            env*=10**(2.45*z*z*(3.-2.*z)/20)
        mix[start:start+size]+=tracks[idx:idx+size]*(env*10**(gain/20))[:,None]
    for length,sign in [(.46,1),(1.12,-1)]:
        n=round(length*RATE)
        mix[::sign][:n]*=np.sin(np.linspace(0,np.pi/2,n,dtype=np.float32))[:,None]**2
    wavfile.write(out,RATE,mix)
    i,peak,rng=level(out)
    gain=min(-17.25-i,-2.3-peak)
    mix*=10**(gain/20)
    assert np.isfinite(mix).all() and np.max(np.abs(mix))<.90
    wavfile.write(out,RATE,np.rint(mix*32767.).astype(np.int16))
    print('Aircraft mix LUFS / peak / range',level(out),flush=True)

def cards(cuts,tall):
    assert not tall
    end=cuts[-1].end
    text=[HEADER]
    def line(a,b,style,tags,words):
        text.append(f'Dialogue: {int(style!="Shape")},{timing(a)},{timing(b)},{style},,0,0,0,,'
                    +'{'+tags+'}'+words+'\n')
    line(0,4.46,'Shape',r'\pos(-300,674)\blur148\fad(320,500)\1a&H87&\p1','m 0 0 l 1280 0 1280 720 0 720 0 0')
    line(.22,4.31,'Serif',r'\move(111,782,111,767)\fad(590,520)\fs101\shad1.6\blur.34','G-CHIG')
    line(.75,4.24,'Label',r'\move(118,907,118,896)\fad(540,480)\fs28\fsp5\shad1','GROB G 109 B   /   LASHAM')
    line(end-5.48,end,'Shape',r'\pos(-350,692)\blur172\fad(1050,0)\1a&H73&\p1','m 0 0 l 2800 0 2800 860 0 860 0 0')
    line(end-5.14,end-.47,'Serif',r'\pos(960,858)\an5\fad(720,660)\fs83\shad1.6\blur.4','Open Sky')
    line(end-4.97,end-.58,'Credit',r'\pos(960,949)\an5\fs25\shad1\fad(730,590)',
         'Based on Open Sky · South Downs by John Marchant     /     Map features © OpenStreetMap contributors')
    line(end-4.90,end-.60,'Credit',r'\pos(960,986)\an5\fs23\shad1\fad(760,550)',
         'Contains OS data © Crown copyright and database right 2026')
    return ''.join(text)

def metadata(cuts,clean):
    return notes(cuts,clean,TITLE,music=False)

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('sound',type=Path)
    p.add_argument('out',type=Path)
    p.add_argument('--camera',type=Path)
    args=p.parse_args()
    base=scan([HERE/'tourer.list'])
    if not args.camera:
        dub(args.sound,base,sequence(base),args.out)
        return
    source=args.camera.resolve(strict=True)
    rows=check_camera(source,WIDTHS['HD'])
    assert set(base)==set(rows) and all(rows[k][1:]==base[k][1:] for k in rows)
    cuts=sequence(rows)
    dest=args.out.resolve()
    dest.mkdir(exist_ok=True,parents=True)
    with tempfile.TemporaryDirectory(dir=dest,prefix='.touring-') as d:
        temp=Path(d)
        master=temp/'tourer.wav'
        dub(args.sound,rows,cuts,master)
        encode(temp,dest,{source.name:source},cuts,'HD',master,single=True,
               feature=NAME,art=cards,metadata=metadata)
    validate(dest/(NAME+'.mp4'),'HD',cuts)
    print('Film LUFS / peak / range',level(dest/(NAME+'.mp4')),flush=True)

if __name__=='__main__':main()
