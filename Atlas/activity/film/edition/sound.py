"""Mix the original scores with the simulator and water effects at 48 kHz."""
import argparse, json, subprocess, re
from pathlib import Path
import numpy as np
from scipy.io import wavfile
from story import cut, scan, FPS

RATE=48000

def sound(p,n):
    rate,a=wavfile.read(p)
    assert rate==RATE and a.shape==(RATE*n,2) and a.dtype==np.int16
    return a.astype(np.float32)/32768.

def level(p):
    cmd=['ffmpeg','-nostdin','-loglevel','info','-i',p,'-vn','-af',
         'loudnorm=I=-16:TP=-1.8:LRA=15:print_format=json','-f','null','-']
    log=subprocess.run(cmd,capture_output=True,text=True,check=True).stderr
    result=json.loads(re.findall(r'\{[^{}]*"input_i"[^{}]+\}',log)[-1])
    return [float(result[k]) for k in ('input_i','input_tp','input_lra')]

def render(cuts,dawn,flight,wash,aircraft,out):
    length=cuts[-1].end
    size=round(length*RATE)
    s={c.label:c.start for c in cuts}
    e={c.label:c.end for c in cuts}
    stage=np.zeros((size,2),np.float32)
    def cue(source,start,end,first,gain,fadein,fadeout):
        lo,hi,offset=[round(t*RATE) for t in (start,end,first)]
        n=hi-lo
        assert 0<=lo<hi<=size and 0<=offset<=len(source)-n,(start,end,first)
        ramp=np.ones(n,np.float32)
        for edge,sign in [(fadein,1),(fadeout,-1)]:
            l=round(edge*RATE)
            x=np.linspace(0,1,l,dtype=np.float32)
            ramp[::sign][:l]*=x*x*(3-2*x)
        stage[lo:hi]+=(ramp*10**(gain/20))[:,None]*source[offset:offset+n]

    # Start with just air. Leave space for switches and the slipstream at
    # the change of score, between the plotted task and the pilot's view.
    sunrise=sound(dawn,96)
    depart=min(3.75,length-180-96)
    cue(sunrise,depart,depart+96,0.,0.,.7,.55)
    cue(sound(flight,180),length-180,length,0.,0.,.55,1.1)
    def dip(a,b,db,lead=.52,tail=.65):
        t=np.arange(round((b+tail)*RATE)-round((a-lead)*RATE),dtype=np.float32)/RATE
        r=np.minimum(np.clip(t/lead,0.,1.),np.clip((b-a+lead+tail-t)/tail,0.,1.))
        pos=round((a-lead)*RATE)
        stage[pos:pos+len(r)]*=(10**(-db/20*r*r*(3.-2.*r)))[:,None]
    dip(s['Aerotow'],e['Release'],2.85)
    dip(s['Release']+.76,s['Release']+2.9,2.8,.65,1.65)
    dip(s['Levers'],e['TurnTrace'],1.7)
    dip(s['ZoomWight'],e['SweepWight'],1.15)
    dip(s['PassPortTwo'],e['PassPortTwo'],1.6)
    dip(s['Haze'],e['Thunder'],.85)
    dip(s['Sails'],e['Cowes'],1.9,1.3,1.1)
    audio=np.fromfile(aircraft,'<f4').reshape(-1,2)
    assert len(audio)==112*RATE and np.isfinite(audio).all()
    water=sound(wash,21)
    cue(audio,0,7.95,63.3,-1.4,.75,4.8)
    # The aerotow, climb, tug camera and release all use the same
    # underlying flight as the pictures. Retime cuts, leaving the sounds
    # of the actual hook and the change in airspeed in sync with the tug.
    for name,t,db,before,after in [
        ('Aerotow',17.2,-16.5,.81,.13),('Climb',27.,-19.65,.12,.11),
        ('Behind',41.25,-21.65,.10,.13),('Release',56.,-16.8,.13,.11)]:
        item=next(c for c in cuts if c.label==name)
        cue(audio,item.start-before,item.end+after,t+item.trim/FPS-before,db,1.18 if before>.5 else before*2,after*2)
    # Bring up a little more air at selected cockpit cuts. It is the
    # glider's unpowered wind and vario, never a motor running off camera.
    for a,b,db in [
        ('Sussex','SweepDowns',-5.),('Levers','TurnTrace',-2.65),
        ('PassPortTwo','PassPortTwo',-1.),
        ('Skyward','Skyward',-1.8),('ZoomNevis','ZoomNevis',-2.0),
        ('PilotRidge','Updraft',-2.4),('CoastPilot','CoastPilot',-2.),
        ('ZoomWight','ZoomWight',-1.),('Afterglow','Afterglow',-5.1)]:
        cue(audio,s[a]-.38,e[b]+.48,63.24,db,.74,.83)
    cue(audio,s['Instrument']-5.02,e['Instrument']+.71,63.138,-1.85,3.32,1.94)
    cue(water,s['Jurassic']+.75,e['Brighstone']+.65,1.24,12.75,4.2,2.4)
    cue(water,s['Sails']-.5,e['Cowes']+.5,0.,13.75,1.2,1.3)
    cue(water,s['WaveTennysonW3']-.38,e['Needles']+.4,5.1,13.1,1.4,1.5)
    cue(water,length-7.4,length,11.3,10.7,2.5,1.8)
    assert np.isfinite(stage).all()
    premix=out.with_suffix('.pre.wav')
    wavfile.write(premix,RATE,stage)
    i,tp,lra=level(premix)
    gain=-16.65-i
    print('Unmastered LUFS / true peak / range',i,tp,lra,'gain',gain,flush=True)
    stage*=10**(gain/20)
    # Control isolated peaks with one smooth stereo envelope. The flat
    # centre covers both ramps so the peak itself receives the full trim.
    from scipy.ndimage import maximum_filter1d, uniform_filter1d
    env=np.max(np.abs(stage),axis=1)
    ceiling=10**(-2.16/20)
    limit=ceiling/np.maximum(ceiling,maximum_filter1d(env,2*1920+1))
    for _ in range(2):
        limit=uniform_filter1d(limit,1921)
    print('Limited portion',float(np.mean(limit<.999)))
    stage*=limit[:,None]
    assert np.max(np.abs(stage))<=ceiling+.0001
    wavfile.write(out,RATE,np.rint(stage*32767).astype(np.int16))
    print('Mixed LUFS / true peak / range',*level(out),flush=True)

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for name in ['dawn','flight','wash','aircraft','output']:p.add_argument(name,type=Path)
    p.add_argument('takes',type=Path,nargs='+')
    a=p.parse_args()
    render(cut(scan(a.takes)),a.dawn,a.flight,a.wash,a.aircraft,a.output)
