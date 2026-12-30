"""Re-encode selected shots only and copy the original AAC and untouched AVC samples."""
from assemble import *
from dataclasses import replace
import hashlib
from itertools import accumulate

def samples(path):
    info=json.loads(sp.check_output(['ffprobe','-v','error','-show_entries','packet=pts,dts,duration,pos,size,flags:stream=time_base,extradata_hash',
        '-show_data_hash','sha256','-select_streams','v:0','-of','json',path]))
    st=info['streams'][0]
    assert st['time_base']=='1/12800'
    return st['extradata_hash'],info['packets']

def test(path,table,chapters):
    total=0
    with path.open('rb') as src:
        for c in chapters:
            assert total==c.clock
            packet=table[total]
            assert 'K' in packet['flags'] and int(packet['pts'])==256*total
            src.seek(int(packet['pos']))
            data=src.read(int(packet['size']))
            idr=False
            while data:
                n=int.from_bytes(data[:4],'big')
                assert 0<n<=len(data)-4
                idr|=data[4]&31==5
                data=data[n+4:]
            assert idr
            block=table[total:total+c.length]
            assert sorted(int(q['pts']) for q in block)==list(range(256*total,256*(total+c.length),256))
            total+=c.length
        assert total==len(table)
        assert all(int(q['duration'])==256 and int(q['dts'])==(i-2)*256 for i,q in enumerate(table))

def compare(base,edits,result,b,e,cuts,flags):
    _,output=samples(result)
    test(result,output,cuts)
    with base.open('rb') as f,edits.open('rb') as g,result.open('rb') as r:
        ii=0
        for c,mask in zip(cuts,flags):
            for i in range(c.clock,c.clock+c.length):
                if mask=='1':
                    source,p=g,e[ii];ii+=1
                else:source,p=f,b[i]
                q=output[i]
                assert int(p['pts'])-int(p['dts'])==int(q['pts'])-int(q['dts'])
                assert p['size']==q['size']
                source.seek(int(p['pos']));r.seek(int(q['pos']))
                assert source.read(int(p['size']))==r.read(int(q['size']))
        assert ii==len(e)
    def sound(p):
        return sp.check_output(['ffmpeg','-v','error','-i',p,'-map','0:a','-c','copy','-f','hash','-'])
    if ' clean.mp4' not in result.name:assert sound(base)==sound(result)
    print(result.name,'verified every picture packet.',len(output)-ii,'original frames,',ii,'replacements',flush=True)

def run(args):
    version=args.format
    sources={p.name:p.resolve() for p in args.reels}
    rows=scan([HERE/'britain.list'])
    revised=set()
    for path in sources.values():
        table=check_camera(path,WIDTHS[version])
        for key,row in table.items():
            assert key not in revised and row[2:]==rows[key][2:],key
            rows[key]=row;revised.add(key)
    cuts=cut(rows)
    flags=''.join('1' if c.label in revised else '0' for c in cuts)
    changes=[]
    t=0
    for c,m in zip(cuts,flags):
        if m=='1':
            changes.append(replace(c,clock=t))
            t+=c.length
    print('Replacement chapters',flags,'length',t,'frames',flush=True)
    temp=args.work.resolve()
    temp.mkdir(exist_ok=True,parents=True)
    output=args.output.resolve()
    output.mkdir(exist_ok=True,parents=True)
    editions=[version] if version=='V' else [version,'clean','small']
    if not args.resume:
        with tempfile.TemporaryDirectory(dir=temp) as d:
            encode(Path(d),temp,sources,changes,version,None,inserts=True,art=lambda c,v:lettering(c,v,True))
    for tag in editions:
        path=Path(EXTENDED+NAMES[tag]+'.mp4')
        base=args.original/('Open Sky - Great Britain - Extended'+NAMES[tag]+'.mp4')
        reel=temp/path
        ms,b=samples(base); es,e=samples(reel)
        assert ms==es,(ms,es)
        test(base,b,cuts);test(reel,e,changes)
        meta=temp/(tag+'.ffmeta');meta.write_text(notes(cuts,tag=='clean'))
        target=output/path
        if not target.exists():
            with tempfile.TemporaryDirectory(dir=output) as d:
                dest=Path(d)/path
                sp.run([args.mux,base,reel,meta,flags,dest],check=True)
                validate(dest,tag,cuts,False)
                compare(base,reel,dest,b,e,cuts,flags)
                dest.rename(target)
        else:compare(base,reel,target,b,e,cuts,flags)

if __name__=='__main__':
    p=argparse.ArgumentParser()
    for key in ['original','output','work','mux']:p.add_argument(key,type=Path)
    p.add_argument('format',choices=('HD','V'))
    p.add_argument('reels',type=Path,nargs='+')
    p.add_argument('--resume',action='store_true')
    run(p.parse_args())
