"""Independent overlap and page ownership QA for the simulator's stock roofs."""
from pathlib import Path
from shapely import affinity
import struct,zlib,math,argparse,collections,json
import shapely as sh
import numpy as np
from build import HEADER,SITE,legacy,utilities
from landmarks import *
def page(folder,e,n):
    start=308*308*3+124*124+61*61*2
    X=int((e-460000)//12000)*12000+460000;Y=int((n-91800)//12000)*12000+91800
    path=folder/f'{X}_{Y}.pages'
    if not path.is_file():return
    slot=int((e-X)//600)+20*int((n-Y)//600)
    with path.open('rb') as f:
        hdr=f.read(6416);magic,x,y=struct.unpack_from('<8sii',hdr)
        assert (magic,x,y)==(b'OSXC0002',X,Y)
        rows=np.frombuffer(hdr,offset=16,dtype='<u4').reshape(400,4)
        size,raw,wet,turf=map(int,rows[slot])
        if not size:return
        after=int(rows[slot:,::3].sum())
        f.seek(-after,2);data=zlib.decompress(f.read(size))
    assert len(data)==raw and (raw-start)%11==0
    for i in range(start,raw,11):
        u,v,a,l,w,style=struct.unpack_from('<HHhHHB',data,i)
        yield e+u*.01,n+v*.01,a*.0001,l*.01,w*.01,style

def shape(x,y,a,l,w):
    return affinity.rotate(sh.box(x-.5*l,y-.5*w,x+.5*l,y+.5*w),a,origin=(x,y),use_radians=True)
def audit(arch,folder,detail=False):
    data=arch.read_bytes();magic,version,n=HEADER.unpack_from(data)
    assert (magic,version,len(data))==(b'OSXCARCH',1,16+SITE.size*n)
    masks=[];footprints=[];pages=set();pieces=[]
    masts=utilities(folder/'Structures.bin')
    ungrouped=[]
    utility_conflicts=0
    for x,y,a,l,w,h,H,k,flags,pal,zero,seed in SITE.iter_unpack(data[16:]):
        x+=502000;y+=108000
        assert not legacy(x,y) and zero==0
        footprint=sh.Point(x,y).buffer(w*.5) if k in (COOLER,ROUND,CHAPTER) else shape(x,y,a,l,w)
        # Include bespoke complexes as well as inferred parish towers.
        utility_conflicts+=len(masts.query(footprint,predicate='intersects'))
        if k in (BELFRY,SPIRE,ROUND,KEEP) and not flags&MAJOR:
            ungrouped.append(footprint)
        if flags&REPLACE:
            margin=3.3 if flags&MAJOR else 1.44
            if k==HALL and flags&MAJOR:margin=10.8 if flags&STONE else 7.8
            masks.append(shape(x,y,a,l+margin,w+margin))
            footprints.append(footprint)
            pieces.append((x,y,k,flags))
            # Largest stock roof half diagonal plus the half diagonal of
            # the measured church, including the page boundary gutter.
            for e in {math.floor((x-502000-230.)/600.)*600+502000,math.floor((x-502000+230.)/600.)*600+502000}:
                for n in {math.floor((y-230.)/600.)*600,math.floor((y+230.)/600.)*600}:pages.add((e,n))
    towers=sh.STRtree(ungrouped)
    duplicates=0
    for i,g in enumerate(ungrouped):
        for j in towers.query(g,predicate='intersects'):
            if j<=i:continue
            q=ungrouped[j]
            duplicates+=int(g.intersection(q).area>.35*min(g.area,q.area))
    masks=np.array(masks);footprints=np.array(footprints);index=sh.STRtree(masks)
    touched=collisions=filtered=roofs=0
    review=[]
    for e,n in sorted(pages):
        for X,Y,A,L,W,style in page(folder,e,n):
            roofs+=1
            bounds=shape(X,Y,A,L,W)
            ids=index.query(bounds,predicate='intersects')
            if not len(ids):continue
            touched+=1
            if sh.contains_xy(masks[ids],X,Y).any():
                filtered+=1;continue
            ratio=sh.union_all(footprints[ids]).intersection(bounds).area/max(.01,L*W)
            if ratio>.19:
                collisions+=1
                review.append([round(ratio,3),round(X),round(Y),round(L),round(W),int(style),','.join(sorted(set(NAMES[pieces[i][2]] for i in ids)))])
    if detail:
        for row in sorted(review,reverse=True)[:30]:print(*row)
    return dict(tested_pages=len(pages),roofs=roofs,overlaps=touched,filtered=filtered,
                remaining_above_19_percent=collisions,utility_conflicts=utility_conflicts,
                ungrouped_towers_above_35_percent_overlap=duplicates)
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('architecture',type=Path);p.add_argument('folder',type=Path);p.add_argument('--detail',action='store_true')
    args=p.parse_args()
    print(json.dumps(audit(args.architecture,args.folder,args.detail)))
