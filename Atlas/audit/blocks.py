"""Offline integrity and coverage checks. Deflate all field & scenery pages,
check every 10 m node against the flight model, deck ranges, images, surface
fractions and data extents. Cached results identify changed inputs by SHA256."""
from pathlib import Path
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from PIL import Image
import numpy as np
import sys,hashlib,json,os,zlib,struct,time,argparse,traceback
work=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(work/'bake'))
from maps import original
root=work/'pack/XC';cache=work/'audit/cache'
cache.mkdir(exist_ok=True)
T=308*308;Z=3*T+124*124;B=Z+61*61*2
pairs=json.loads((work/'region.json').read_text())
def save(f,a):
    tmp=f.with_suffix('.new');tmp.write_text(json.dumps(a,indent=2));tmp.replace(f)
def inspect(q):
    x,y=q;key=f'{x}_{y}';f=cache/(key+'.json')
    src=[root/(key+s) for s in ('.pages','.dtm','.air','.jpg','.may.jpg')]
    if not all(p.exists() for p in src):return
    v=[(p.name,p.stat().st_size,p.stat().st_mtime_ns) for p in [Path(__file__),*src]]
    revision=hashlib.sha256(json.dumps(v).encode()).hexdigest()
    if f.is_file():
        r=json.loads(f.read_text())
        if r.get('version')==revision:return r
    h={p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in src}
    data=src[0].read_bytes();assert struct.unpack_from('<8sii',data)==(b'OSXC0002',x,y)
    terrain=np.fromfile(src[1],'<i2').reshape(1201,1201);assert terrain.min()>=-1000 and terrain.max()<15000
    cover=np.fromfile(src[2],'u1').reshape(240,240,4)
    assert abs(cover.sum(axis=2).astype('i4')-255).max()<=2
    for p in src[3:]:
        with Image.open(p) as im:
            assert im.size==(1208,1208) and im.mode=='RGB'
            im.load();assert np.asarray(im).max(axis=2).mean()>11
    pos=6416
    magic,n=struct.unpack_from('<8sI',data,pos);pos+=12
    assert magic==b'SDDECK01' and n<=16000
    for j in range(n):
        ident,k,mode,l,w=struct.unpack_from('<IBBHf',data,pos);pos+=12
        assert k in [0,9] and mode<=2 and 2<=l<=225 and 1<w<19
        xyz=np.frombuffer(data,'<f4',l*3,pos).reshape(l,3)+[502000,108000,0]
        assert ((xyz>=[x-500,y-500,-99.9])&(xyz<=[x+12500,y+12500,1499.9])).all(),(ident,j,xyz.min(axis=0),xyz.max(axis=0))
        pos+=12*l
    stat=Counter(bridges=n)
    for i in range(400):
        a,b=i%20*60,i//20*60
        c,l,wet,t=struct.unpack_from('<IIII',data,16+16*i)
        if original(x+a*10,y+b*10):
            assert (c,l,wet,t)==(0,0,0,0);continue
        assert 0<c<=1048576 and B<=l<=B+11*20000 and (l-B)%11==0 and wet<2 and t<=3*T+512
        raw=zlib.decompress(data[pos:pos+c]);assert len(raw)==l;pos+=c
        assert int(np.min(np.frombuffer(raw,'u1',T))<128)==wet
        z=np.frombuffer(raw,'<i2',61*61,Z).reshape(61,61).cumsum(axis=1,dtype=np.int32)
        assert np.array_equal(z,terrain[b:b+61,a:a+61]),(key,i,'terrain mismatch')
        if t:
            rawt=zlib.decompress(data[pos:pos+t]);assert len(rawt)==3*T
            pos+=t;stat['cultivated_pages']+=1
        stat['pages']+=1;stat['roofs']+=(l-B)//11;stat['wet_pages']+=wet
    assert pos==len(data)
    stats=json.loads((root.parent/(key+'.json')).read_text())
    for k in ('bridges','pages','roofs'):assert stat[k]==stats.get(k,0)
    stat.update({k:stats.get(k,0) for k in ('water_m2','fields_m2','woody_m2','transport_m2')})
    r=dict(version=revision,block=key,stats=stat,files=h,bytes=sum(p.stat().st_size for p in src))
    save(f,r)
    return r
def check(q):
    try:return inspect(q)
    except Exception as e:
        print(q,traceback.format_exc()[-380:],flush=True);return False
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--watch',type=int,default=0);p.add_argument('--jobs',type=int,default=3)
    args=p.parse_args();last=None
    while True:
        with ThreadPoolExecutor(args.jobs) as pool:allblocks=list(pool.map(check,pairs))
        ok=[q for q in allblocks if q];fail=[q for q,r in zip(pairs,allblocks) if r is False]
        stats=Counter()
        for r in ok:stats.update(r['stats'])
        status=dict(checked=len(ok),needed=len(pairs),failed=fail,stats=stats,bytes=sum(r['bytes'] for r in ok))
        if last!=status:save(work/'audit/results.json',status);print(time.strftime('%T'),len(ok),'checked',len(fail),'invalid',flush=True);last=status
        if len(ok)==len(pairs):
            assert stats['pages']==167108
            (work/'audit/blocks.sha256').write_text(''.join(f'{d}  {k}\n' for q in ok for k,d in q['files'].items()))
            print('Complete',status);break
        if not args.watch:raise SystemExit(1)
        time.sleep(args.watch)
