"""Independent file, habitat, separation, population and density checks."""
from pathlib import Path
import argparse, csv, zlib, json, math, hashlib, struct, time
from concurrent.futures import ThreadPoolExecutor
from functools import partial
import numpy as np
from scipy.spatial import cKDTree
from cameras import File, names, ranges

labels = ('sheep','beef','milk','ponies','deer','goats')
families = np.array([k for k,(lo,hi) in enumerate(ranges.values()) for _ in range(lo,hi)],np.uint8)
space = np.array([103,197,197,202,159,103],np.int32)
slopes = np.array([5,3,2,2,4,4],np.uint8)
valid = np.array([[h in allowed for h in range(9)] for allowed in
                  ((1,2,3,4,6),(1,2,4,6),(1,4,6),(1,2,4,5,6),(1,2,3,4,6),(1,2,3,4,6))])
def require(b,s):
    if not b: raise ValueError(s)
def decode(path,dtype,d):
    return np.frombuffer(zlib.decompress(path.read_bytes()),dtype).reshape(d,d)
def inspect(row,f,root):
    e=int(row['e']); n=int(row['n'])
    stem=f'{e}_{n}'
    x0,xe=divmod(e-64000,600)
    y0,ye=divmod(n+4200,600)
    require(xe==ye==0 and x0%10==0 and y0%10==0 and 0<=x0<=f.w-10 and 0<=y0<=f.h-10,stem)
    pages=(x0+np.arange(10)[None,:]+f.w*(y0+np.arange(10)[:,None])).ravel()
    a,b=f.offset[pages].astype(int),f.offset[pages+1].astype(int)
    count=(b-a).sum()
    want=np.array([int(row[k]) for k in labels])
    require(count==want.sum() and np.count_nonzero(b-a)==int(row['pages']),stem+' pages')
    if not count:return None
    page=np.repeat(np.arange(100),b-a)
    i=np.arange(count)+np.repeat(a-np.r_[0,(b-a).cumsum()[:-1]],b-a)
    t=f.points[i]
    x=(page%10)*60000+t['x'];y=(page//10)*60000+t['y']
    require(max(t['x'].max(),t['y'].max())<60000,stem+' local range')
    # Opposite sides of a six-kilometre boundary are always at least
    # twelve metres apart. Test every closer pair within each block.
    require(min(x.min(),y.min())>=600 and max(x.max(),y.max())<599400,stem+' border distance')
    types=t['coat']&31; young=(t['coat']&32)!=0
    m=families[types]
    require(np.all(np.bincount(m,minlength=6)==want),stem+' counts')
    require(np.all(np.bincount(m[young],minlength=6)==[int(row[k+'Young']) for k in labels]),stem+' age')
    lattice=decode(root/'fields'/(stem+'.mask'),'<u2',1000)
    habitat=decode(root/'habitat'/(stem+'.bin'),'u1',500)
    u=x//600;v=y//600
    c=lattice[v,u]
    for j in range(-1,2):
        for k in range(-1,2):
            p=lattice[v+j,u+k]
            h=habitat[(v+j)//2,(u+k)//2]
            require(np.all((p!=0)&((p&255)==(c&255))&valid[m,h]&((p>>13)<=slopes[m])),stem+' parcel or habitat')
    h=habitat[v//2,u//2]
    hist=np.bincount(9*m+h,minlength=54).reshape(6,9)
    require(np.all(hist.sum(axis=0)[1:7]==[int(row[f'habitat{k}']) for k in range(1,7)]),stem+' habitat totals')
    coords=np.column_stack([x,y])
    tree=cKDTree(coords)
    pairs=tree.query_pairs(404,output_type='ndarray')
    i,j=pairs.T
    d=np.sum((coords[i]-coords[j])**2,axis=1)
    require(np.all(d>=(space[m[i]]+space[m[j]])**2),stem+' inter-animal clearance')
    mixed=np.zeros(6,np.int64)
    # Adjacent family, excluding animals separated by a known field boundary.
    cross=tree.query_pairs(1700,output_type='ndarray')
    i,j=cross.T
    mismatch=(m[i]!=m[j])&((c[i]&255)==(c[j]&255))
    if mismatch.any():
        mixed=np.bincount(m[np.unique(cross[mismatch])],minlength=6)
    # Peak counts in each hectare, then count the occupied grid squares.
    grid=x//10000+60*(y//10000)
    squares=np.bincount(grid+3600*m.astype(int),minlength=21600).reshape(6,-1)
    density=np.stack([np.bincount(s,minlength=401)[:401] for s in squares])
    require(squares.max()<401,stem+' overfull')
    return (np.bincount(types,minlength=32),hist,density,mixed)
def main():
    p=argparse.ArgumentParser()
    p.add_argument('data',type=Path)
    p.add_argument('-j',type=int,default=6)
    args=p.parse_args();src=args.data
    start=time.monotonic()
    f=File(src);n=len(f.points)
    with src.open('rb') as inp:
        magic,w,h,heads,crc=struct.unpack('<8s4I',inp.read(24))
        digest=hashlib.sha256()
        inp.seek(0)
        digest.update(inp.read(24));state=0
        while chunk:=inp.read(2**22):
            digest.update(chunk);state=zlib.crc32(chunk,state)
        require(state==crc and heads==n and magic==b'OSFARM01','header or CRC')
    pages=np.diff(f.offset)
    require(f.offset[0]==0 and f.offset[-1]==n and pages.max()<=10000,'page index')
    with src.with_suffix('.tsv').open() as inp:
        rows=list(csv.DictReader(inp,delimiter='\t'))
    require(len({(r['e'],r['n']) for r in rows})==len(rows),'repeated area')
    require(sum(int(r[k]) for r in rows for k in labels)==n,'totals mismatch')
    counts=np.zeros(32,np.int64)
    hist=np.zeros((6,9),np.int64)
    density=np.zeros((6,401),np.int64)
    mixed=np.zeros(6,np.int64)
    with ThreadPoolExecutor(args.j) as workers:
        for i,cell in enumerate(workers.map(partial(inspect,f=f,root=src.parent),rows)):
            if cell:
                counts+=cell[0];hist+=cell[1];density+=cell[2];mixed+=cell[3]
            if i%1000==999:print(i+1,round(time.monotonic()-start,1),flush=True)
    require(counts.sum()==n,'missing heads')
    result={'sha256':digest.hexdigest(),'heads':n,'blocks':len(rows),'pages':int(np.count_nonzero(pages)),
            'max_page':int(pages.max()),'nine_cell_checks':9*n,'types':dict(zip(names,counts.tolist())),'habitat':hist.tolist(),
            'close_other_family':mixed.tolist(),'density':{}}
    for i,k in enumerate(labels):
        occupied=density[i].copy();occupied[0]=0
        row={'ha_occupied':int(occupied.sum()),'max':int(np.nonzero(occupied)[0].max(initial=0))}
        for q in (.5,.95,.99,.999):
            row[str(q)]=int(np.searchsorted(occupied.cumsum(),q*occupied.sum()))
        result['density'][k]=row
    src.with_suffix('.validation.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(result))
if __name__=='__main__':main()
