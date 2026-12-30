"""Check every terrain sample, coverage raster, sheet seam and OS tidal mark."""
import argparse
import io
import json
from collections import Counter
from pathlib import Path
from zipfile import ZipFile
import cv2
import numpy as np
import pyogrio.raw
import shapely

if __package__:
    from .build import digest, CREDIT
    from .cover import sheet, files, TYPES
    from .fetch import MANIFEST, lookup
else:
    from build import digest, CREDIT
    from cover import sheet, files, TYPES
    from fetch import MANIFEST, lookup

# Check inland, intertidal and coastal terrain, including islands. Coordinates
# are test cells in the vicinity of each feature, not navigation fixes.
PROBES = {
    'Lasham': (467800,143580,170,200,1),
    'Isle of Wight': (445000,83000,55,90,1),
    'Solent': (430000,90000,-5,5,0),
    'Cairn Gorm': (300500,804000,1200,1250,1),
    'Yr Wyddfa': (260950,354300,1030,1095,1),
    'Scafell Pike': (321520,507210,950,985,1),
    'Ben Nevis': (216675,771275,1300,1350,1),
    'St Kilda': (109750,899500,360,420,1),
    'Cornwall': (135500,25100,70,110,1),
}


def check(ok,text):
    if not ok:
        raise ValueError(text)


def terrain(archive,data,grid,valid):
    info=json.loads((data/'t50.json').read_bytes())
    check(digest(archive)==info['source_sha256'],'Source checksum')
    for name,expected in info['sha256'].items():
        check(digest(data/name)==expected,name+' checksum')
    check(grid.shape==valid.shape==tuple(info['shape']),'Grid shape')
    check(grid.dtype=='<f4' and valid.dtype=='u1','Grid data types')
    mask=np.zeros((grid.shape[0]//200,grid.shape[1]//200),np.uint8)
    count=0
    with ZipFile(archive) as store:
        for name in store.namelist():
            if not name.lower().endswith('.zip'):continue
            with ZipFile(io.BytesIO(store.read(name))) as tile:
                src=io.BytesIO(tile.read(next(k for k in tile.namelist() if k.lower().endswith('.asc'))))
            # Independent numeric parser. Compare the source north-first
            # orientation to the corresponding reversed destination slice.
            hdr=[float(src.readline().split()[1]) for i in range(5)]
            i,j=int(hdr[2]//50),int(hdr[3]//50)
            if not (0<=i<grid.shape[1] and 0<=j<grid.shape[0]):continue
            expected=np.loadtxt(src,dtype='<f4')
            got=grid[j:j+200,i:i+200][::-1]
            check(np.array_equal(expected,got),name+' height mismatch')
            mask[j//200,i//200]=1
            count+=expected.size
    check(count==info['valid_samples'],'Height count')
    for j,row in enumerate(mask):
        sel=np.s_[j*200:j*200+200,:]
        check((valid[sel]==row.repeat(200)).all(),f'Supply mask at {j}')
        check(not np.any(grid[sel][valid[sel]==0]),f'Uninitialised height at {j}')
    return count


def join_runs(delta):
    # Longest straight sea / non-sea change along a 10 or 100 km seam.
    idx=np.flatnonzero(np.diff(np.r_[False,delta,False]))
    if not idx.size:return 0,0
    sizes=idx[1::2]-idx[::2]
    k=sizes.argmax()
    return int(sizes[k]),int(idx[k*2])


def tidal(path,a,x,y):
    _,_,wkb,attrs=pyogrio.raw.read(path,columns=['CLASSIFICA'])
    geometry=shapely.from_wkb(wkb)
    result={}
    for kind,marine in [('High Water Mark',(a==0)|(a==7)),('Low Water Mark',a==0)]:
        points=shapely.get_coordinates(geometry[attrs[0]==kind])
        i=np.floor((points[:,0]-x)/20).astype(int)
        j=np.floor((points[:,1]-y)/20).astype(int)
        sel=(i>=2)&(j>=2)&(i<a.shape[1]-2)&(j<a.shape[0]-2)
        i,j=i[sel],j[sel]
        counts=[int(i.size)]
        for size in (3,5):
            edge=cv2.morphologyEx(marine.view(np.uint8),cv2.MORPH_GRADIENT,
                                  np.ones((size,size),np.uint8))
            counts.append(int(edge[j,i].sum()))
        result[kind]=counts
    return result


def run(args):
    data=args.data
    grid=np.load(data/'t50.npy',mmap_mode='r')
    valid=np.load(data/'t50-valid.npy',mmap_mode='r')
    manifest=json.loads(args.manifest.read_bytes())
    dem=lookup(args.source,args.previous,manifest['terrain']['fileName'])
    source_count=terrain(dem,data,grid,valid)
    print(source_count,'samples verified from the original ASCII',flush=True)
    archives={item['area']:item for item in manifest['sheets']}
    features=Counter()
    counts=np.zeros(8,np.int64)
    marks=Counter()
    seams=[]
    h,w=grid.shape
    check(h%2000==w%2000==0,'Extent must be whole 100 km grid squares')
    top={}
    west=None
    tiles={}
    def seam(delta,e,n,direction):
        length,offset=join_runs(delta)
        if length:
            seams.append([length*20,e+(offset*20 if direction=='E' else 0),
                          n+(offset*20 if direction=='N' else 0),direction])
    for y in range(0,h*50,100000):
        for x in range(0,w*50,100000):
            code=sheet(x,y)
            path=data/'cover'/f'{x}_{y}.npy'
            info=json.loads(path.with_suffix('.json').read_bytes())
            check(info['sheet']==code and digest(path)==info['sha256'],code+' identity')
            a=np.load(path,mmap_mode='r')
            tiles[x,y]=a
            check(a.shape==(5000,5000) and a.dtype=='u1',code+' dimensions')
            c=np.bincount(a.ravel(),minlength=8)
            check(c.tolist()==info['counts'] and c.shape==(8,),code+' classes')
            counts+=c
            features.update(info['stats'])
            water=(a==0)|(a==7)
            if x:seam(west!=water[:,0],x,y,'N')
            if y:seam(top[x]!=water[0,:],x,y,'E')
            west=water[:,-1].copy()
            top[x]=water[-1,:].copy()
            for offset in range(500,5000,500):
                seam(water[:,offset]!=water[:,offset-1],x+offset*20,y,'N')
                seam(water[offset,:]!=water[offset-1,:],x,y+offset*20,'E')
            checks={}
            if code in archives:
                layers=files(args.source,args.previous,archives[code])
                if 'TidalBoundary' in layers:
                    checks=tidal(layers['TidalBoundary'],a,x,y)
                    for key,v in checks.items():
                        for label,n in zip(['vertices','within_1_px','within_2_px'],v):
                            marks[key+' '+label]+=n
            print(code,checks,flush=True)
    probes={}
    for name,(x,y,lo,hi,cls) in PROBES.items():
        if x>=w*50 or y>=h*50:continue
        a=tiles[x//100000*100000,y//100000*100000]
        z=float(grid[y//50,x//50])
        c=int(a[y%100000//20,x%100000//20])
        check(lo<=z<=hi and c==cls,name+' reference cell')
        probes[name]=[x,y,round(z,2),c]
    out=dict(credit=CREDIT,samples_matched=source_count,sheets=len(tiles),
             counts=dict(zip(TYPES,counts.tolist())),input_features=dict(features),
             tidal_checks=dict(marks),longest_joins_m=sorted(seams,reverse=True)[:8],
             probes_bng_m_class=probes)
    report=json.dumps(out,indent=2,ensure_ascii=False)+'\n'
    print(report)
    (data/'verified.json').write_text(report)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('source',type=Path)
    p.add_argument('data',type=Path)
    p.add_argument('--previous',type=Path)
    p.add_argument('--manifest',type=Path,default=MANIFEST)
    run(p.parse_args())
