"""Cut and verify native cameras. Portrait cockpit takes adjust the camera in the simulator."""
from pathlib import Path
from fractions import Fraction
import sys, csv, os, json, time, subprocess as sp, argparse, wave, tempfile
from contextlib import contextmanager
import numpy as np
import cv2
from story import BUILD, FPS, EXTENDED, cut, scan, report, chapters, HERE, EDIT, FADES
from cards import lettering

WIDTHS={'HD':(2560,1440),'V':(1080,1920),'small':(1280,720)}
NAMES={'HD':'','V':' 9x16','clean':' clean','small':' mobile'}

def probe(path,frames=False):
    cmd=['ffprobe','-v','error','-show_streams','-show_format','-show_chapters','-of','json']
    if frames:cmd+=['-count_frames','-threads','5']
    else:cmd+=['-count_packets']
    return json.loads(sp.check_output([*cmd,path]))

def check_camera(folder,dimensions):
    path=folder/'camera.mkv'
    reel=probe(path)
    v,=reel['streams']
    assert Fraction(v['avg_frame_rate'])==FPS
    assert v['pix_fmt']=='yuv444p' and v['color_space']=='bt709' and v['color_range']=='tv'
    assert (v['width'],v['height'])==dimensions
    rows=scan([folder])
    assert all(r[0]==folder.name for r in rows.values())
    entries=[(name,i) for name,row in rows.items() for i in range(row[2])]
    with (folder/'frames.csv').open() as fp:metrics=list(csv.DictReader(fp))
    assert entries==[(m['name'],int(m['frame'])) for m in metrics]
    assert all(int(r['texture']) and (int(r['page'])>=0 or not int(r['detail'])) and
               float(r['agl'])>1 for r in metrics)
    assert int(v['nb_read_packets'])==len(entries)
    assert abs(float(reel['format']['duration'])-len(entries)/FPS)<.0001
    print(time.strftime('%T'),folder.name,'verified',len(entries),'frames',flush=True)
    return rows

def notes(cuts,clean,title='Open Sky – Great Britain',music=True):
    credit=('Based on Open Sky · South Downs by John Marchant. Non-commercial use. '
            'Map features © OpenStreetMap contributors, https://www.openstreetmap.org/copyright. '
            'Contains OS data © Crown copyright and database right 2026. See accompanying credits.')
    note=f'Simulator footage from the development build of Open Sky Atlas {BUILD} for Mac. Private preview. '
    if title=='Open Sky – Great Britain':note='Open Sky Atlas 280711 and revised shots from Open Sky Atlas '+BUILD+' for Mac. Private preview. '
    if clean:note+='Silent.'
    else:
        if music:note+='Original score created with Sound. '
        note+='Cockpit audio from the simulator.'
    meta=[';FFMETADATA1','title='+title,'date=2026',
          'artist=Open Sky Atlas','copyright='+credit,'comment='+note]
    for c in cuts:
        meta+=['','[CHAPTER]','TIMEBASE=1/1000',f'START={c.clock*20}',f'END={(c.clock+c.length)*20}','title='+c.title]
    return '\n'.join(meta)+'\n'

@contextmanager
def frames(path,frame,count,downsample=None):
    cmd=['ffmpeg','-nostdin','-v','error','-xerror','-threads','4','-ss',f'{frame/FPS:.4f}',
         '-i',path,'-fps_mode','passthrough','-an','-frames:v',str(count),'-threads','1',
         '-c:v','rawvideo','-pix_fmt','yuv444p','-f','rawvideo','pipe:1']
    if downsample:
        w,h=downsample
        cmd[-1:-1]=['-filter_threads','4','-vf',f'scale={w}:{h}:flags=lanczos+accurate_rnd:in_color_matrix=bt709:out_color_matrix=bt709']
    process=sp.Popen(cmd,stdout=sp.PIPE,bufsize=1048576)
    try:
        yield process.stdout
    finally:
        process.stdout.close()
        status=process.wait()
    if status:raise RuntimeError((path,frame,count,status))

def season(width,height):
    # Use one world-space take twice with precisely the same actor, path,
    # shutter and lens. The feathered front travels from the far-left edge
    # across the path. A slight curve follows the lay of the land.
    x=np.linspace(0,1,width,dtype=np.float32)
    y=((np.arange(height,dtype=np.float32)+.5)-height*.5)/width
    return x[None,:]+(.19*y+.045*np.sin(y*5.8))[:,None]+.026*np.sin(6*x)[None,:]

def dissolve(output,green,gold,width,height,n):
    size=width*height*3
    field=season(width,height)
    span=.14 if n==150 else .32
    lo,hi=field.min()-span,field.max()+span
    plane=np.empty((3,height,width),np.uint8)
    for i in range(n):
        a,b=green.read(size),gold.read(size)
        assert len(a)==len(b)==size
        u=((i+.5)/n-.196)/.608
        if u<=0:output.write(a);continue
        if u>=1:output.write(b);continue
        edge=lo+(hi-lo)*(u+.3*u*(1.-u)*(2.*u-1.))
        weight=np.clip((edge+span-field)*(.5/span),0.,1.)
        weight*=weight*(3-2*weight)
        opposite=1.-weight
        for dest,x,y in zip(plane,np.frombuffer(a,np.uint8).reshape(plane.shape),
                            np.frombuffer(b,np.uint8).reshape(plane.shape)):
            cv2.blendLinear(x,y,opposite,weight,dest)
        output.write(memoryview(plane).cast('B'))

def blend(output,left,right,n,size):
    # Incoming and outgoing handles use real frames on both sides, keeping
    # sky movement continuous across the two speeds of the weather clock.
    for j in range(n):
        x=left.read(size)
        y=right.read(size)
        assert len(x)==len(y)==size
        v=(j+.5)/n
        u=v*v*(3.-2.*v)
        a,b=np.frombuffer(x,np.uint8),np.frombuffer(y,np.uint8)
        output.write(memoryview(cv2.addWeighted(a,1.-u,b,u,0.)).cast('B'))

def run_camera(pipe,cuts,sources,width,height,oversampled):
    cv2.setNumThreads(4)
    size=width*height*3
    t=time.monotonic()
    for i,c in enumerate(cuts):
        path=sources[c.reel]/'camera.mkv'
        down=(width,height) if c.reel in oversampled else None
        with frames(path,c.first,c.length,down) as stream:
            if c.alternate>=0:
                with frames(path,c.alternate,c.length) as alt:dissolve(pipe,stream,alt,width,height,c.length)
            else:
                # No intermediate uncompressed files, colour resampling,
                # or edit points snapped to a compression boundary.
                head=40 if c.label=='Nightfall' else 0
                tail={'Light':46,'Evening':25}.get(c.label,0)
                if head:
                    prev=cuts[i-1]
                    assert prev.label=='Afterglow'
                    with frames(sources[prev.reel]/'camera.mkv',prev.first+prev.length,head) as before:
                        blend(pipe,before,stream,head,size)
                count=size*(c.length-head-tail)
                while count:
                    buf=stream.read(min(2097152,count))
                    if not buf:raise EOFError(c)
                    pipe.write(buf)
                    count-=len(buf)
                if tail:
                    nxt=cuts[i+1]
                    assert nxt.trim>=tail
                    with frames(sources[nxt.reel]/'camera.mkv',nxt.first-tail,tail) as after:
                        blend(pipe,stream,after,tail,size)
        rate=(c.clock+c.length)/(time.monotonic()-t)
        print(time.strftime('%T'),f'{i+1:02d}/{len(cuts)}',c.label,f'→ {c.end:g}s | {rate:.1f} fps',flush=True)

def validate(file,version,cuts,full=True):
    data=probe(file,full)
    assert len(data['chapters'])==len(cuts)
    for x,c in zip(data['chapters'],cuts):
        assert x['tags']['title']==c.title
        assert abs(float(x['start_time'])-c.start)<.0001 and abs(float(x['end_time'])-c.end)<.0001
    total=cuts[-1].end
    v,=[s for s in data['streams'] if s['codec_type']=='video']
    assert int(v['nb_read_frames' if full else 'nb_read_packets'])==int(v['nb_frames'])==round(total*FPS)
    assert (v['width'],v['height'])==WIDTHS.get(version,WIDTHS['HD'])
    assert v['codec_name']=='h264' and v['pix_fmt']=='yuv420p'
    assert v['color_space']==v['color_transfer']==v['color_primaries']=='bt709'
    assert Fraction(v['r_frame_rate'])==Fraction(v['avg_frame_rate'])==FPS
    assert abs(float(v['duration'])-total)<.0001 and float(v['start_time'])==0
    assert abs(float(data['format']['duration'])-total)<.001
    assert any(f'Atlas {v} for Mac' in data['format']['tags']['comment'] for v in ('280711',BUILD))
    a=[s for s in data['streams'] if s['codec_type']=='audio']
    if version=='clean':assert not a
    else:
        s,=a
        assert s['codec_name']=='aac' and s['channels']==2 and s['sample_rate']=='48000'
        assert abs(float(s['duration'])-total)<.001 and abs(float(s['start_time']))<.001
    with file.open('rb') as f:assert b'moov' in f.read(256)
    print(time.strftime('%T'),file.name,file.stat().st_size,v['nb_frames'],'frames',len(a),'audio tracks',flush=True)


def encode(temp,dest,sources,cuts,version,master,proof=False,single=False,oversampled=(),
           *,feature=EXTENDED,art=lettering,metadata=notes,inserts=False):
    width,height=WIDTHS[version]
    total=cuts[-1].end
    tall=version=='V'
    copies=[version] if tall or single else [version,'small','clean']
    basename=feature if not proof else 'Transition check'
    files={v:Path(basename+NAMES[v]+'.mp4') for v in copies}
    for path in files.values():
        if (dest/path).exists():raise FileExistsError(dest/path)
    (temp/'lettering.ass').write_text(art(cuts,tall))
    for j in [0,1]:(temp/f'meta{j}.txt').write_text(metadata(cuts,j==1))
    if not proof and not inserts:
        with wave.open(str(master),'rb') as f:
            assert (f.getframerate(),f.getnchannels(),f.getnframes())==(48000,2,round(total*48000))
    command=['ffmpeg','-n','-nostdin','-loglevel','error','-xerror','-filter_complex_threads','5',
             '-f','rawvideo','-s',f'{width}x{height}','-r',str(FPS),'-pix_fmt','yuv444p',
             '-colorspace','bt709','-color_range','tv','-i','pipe:0',
             '-t',str(total),'-i',str(master),'-f','ffmetadata','-i','meta0.txt',
             '-f','ffmetadata','-i','meta1.txt']
    opening='[0:v]setparams=color_primaries=bt709:color_trc=bt709:colorspace=bt709:range=tv,'
    if 'clean' in copies:opening+='split=2[pre][clean];[pre]'
    graph=opening+f'ass=lettering.ass,fade=t=in:st=0:d=0.34,fade=t=out:st={total-.84:.3f}:d=0.78'
    if inserts:
        command=command[:command.index('-t')]
        graph=opening+'ass=lettering.ass'
    if 'small' in copies:
        graph+=',split=2[HD][phone];[phone]scale=1280:720:flags=lanczos[small]'
    else:graph+=f'[{version}]'
    command+=['-filter_complex',graph]
    for tag,path in files.items():
        small=tag=='small'
        clean=tag=='clean'
        md='3' if clean else '2'
        command+=['-map',f'[{tag}]','-map_metadata',md,'-map_chapters',md]
        if inserts:command=command[:-4]+['-an']
        elif clean:command+=['-an']
        else:command+=['-map','1:a:0','-c:a','aac','-b:a','160k' if small else '256k','-ar','48000']
        command+=['-c:v','libx264','-x264-params','colorprim=bt709:transfer=bt709:colormatrix=bt709','-preset','veryfast','-crf','21.8' if small else '16',
                  '-g','100','-force_key_frames',','.join(str(c.start) for c in cuts),
                  '-threads',str(4 if small else 9 if len(copies)==1 else 7),
                  '-pix_fmt','yuv420p','-profile:v','high','-color_primaries','bt709',
                  '-color_trc','bt709','-colorspace','bt709','-color_range','tv',
                  '-movflags','+faststart','-fps_mode','passthrough']
        if small:command+=['-maxrate','5800k','-bufsize','9200k']
        command.append(path)
    print(time.strftime('%T'),'Encoding',copies,flush=True)
    with sp.Popen(command,cwd=temp,stdin=sp.PIPE,bufsize=2097152) as process:
        run_camera(process.stdin,cuts,sources,width,height,oversampled)
        process.stdin.close()
        if process.wait():raise RuntimeError('encode')
    for tag,path in files.items():
        # Retain all finalised copies locally even if a metadata check
        # fails, to permit inspection without rerendering the film.
        (temp/path).rename(dest/path)
    if not inserts:
        for tag,path in files.items():validate(dest/path,tag,cuts,full=False)

def plan(rows,directory):
    cuts=cut(rows)
    labels=[]
    for c in cuts:
        for name in [c.source,FADES.get(c.source)]:
            if name and name not in labels:labels.append(name)
    listing=''.join(rows[k][3]+'\n' for k in labels)
    (directory/'britain.list').write_text(listing)
    chapters(cuts,directory/'locations.tsv')
    return cuts

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output',type=Path)
    parser.add_argument('version',choices=['HD','V'])
    parser.add_argument('master',type=Path)
    parser.add_argument('folders',nargs='*',type=Path)
    parser.add_argument('--supersample',action='append',type=Path,default=[],
                        help='Larger native sensor with the same ratio and a subset of identical camera tracks')
    parser.add_argument('--proof',action='store_true')
    parser.add_argument('--verify',action='store_true')
    parser.add_argument('--single',action='store_true')
    args=parser.parse_args()
    dest=args.output.resolve()
    dest.mkdir(exist_ok=True,parents=True)
    version=args.version
    if args.verify:
        for tag in ([version] if version=='V' or args.single else ['HD','small','clean']):
            validate(dest/(EXTENDED+NAMES[tag]+'.mp4'),tag,cut(scan([HERE/'britain.list'])))
        return
    inputs={fp.name:fp.resolve(strict=True) for fp in args.folders}
    rows={}
    for fp in inputs.values():
        new=check_camera(fp,WIDTHS[version])
        assert not rows.keys()&new.keys()
        rows.update(new)
    replacements=set()
    for alt in args.supersample:
        assert alt.name not in inputs
        dimensions=(3840,2160) if version=='HD' else (1728,3072)
        alt=alt.resolve(strict=True)
        new=check_camera(alt,dimensions)
        assert all(rows[k][2:]==value[2:] for k,value in new.items())
        rows.update(new)
        inputs[alt.name]=alt
        replacements.add(alt.name)
    edit='Daybreak EarsMay Light Evening:7:8.2 Afterglow:0.54:6 Nightfall:15.2:2.8' if args.proof else EDIT
    cuts=cut(rows,edit)
    report(cuts)
    with tempfile.TemporaryDirectory(prefix='.working-',dir=dest) as d:
        temp=Path(d)
        if not args.proof:
            plan(rows,temp)
            for f in ['locations.tsv','britain.list']:
                if (temp/f).read_bytes()!=(HERE/f).read_bytes():
                    raise RuntimeError('Camera or cut diverged from the edit. Check '+f)
        encode(temp,dest,inputs,cuts,version,args.master.resolve(),args.proof,args.single,replacements)

if __name__=='__main__':
    main()
