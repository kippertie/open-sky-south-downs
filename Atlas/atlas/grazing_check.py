"""Read back and compare the changed agriculture layers with the originals.

For each common 8-cell border, count new discrepancies separately from
old rasterisation differences. Retain the edges for comparisons at the
next 12 km boundary. Nothing from this audit enters the delivered scenery.
"""
from .upland_farms import (path,STATS,FORE,BASE,name,areas,original,extract,
                           collections,stamp,zlib,hashlib,time,write,np,json)
from concurrent.futures import ProcessPoolExecutor
from functools import lru_cache
from pathlib import Path
import argparse,io
EDGE=STATS/'edge'
def decoded(blob):
    raw=zlib.decompress(blob)
    assert len(raw)==308*308*3
    return np.frombuffer(raw,'u1').reshape(3,308,308)

def compare(a,b,stats,scope):
    before=(a[0]==b[0])&(a[2]==b[2])
    after=(a[1]==b[1])&(a[3]==b[3])
    relevant=(a[0]!=a[1])|(b[0]!=b[1])
    stats[scope+'checked']+=int(relevant.sum())
    stats[scope+'existing']+=int((relevant&~before).sum())
    stats[scope+'introduced']+=int((relevant&before&~after).sum())

def check(arg):
    xy,manifest=arg
    tag=name(*xy)
    stats=collections.Counter()
    old=path(xy);new=FORE/(tag+'.pages')
    record=json.loads((STATS/(tag+'.json')).read_bytes())
    assert record['version']==[manifest,old.stat().st_size,old.stat().st_mtime_ns]
    if not record.get('pages'):
        assert not new.exists() or new.samefile(old)
        return stats
    assert new.is_file() and not new.is_symlink() and not old.samefile(new)
    x,y,addon,before=extract(old);e,n,again,after=extract(new)
    assert (x,y)==(e,n)==xy and addon==again and len(before)==len(after)==400
    # Make changed neighbourhoods and boundary strips directly comparable.
    touched={i for i,(a,b)in enumerate(zip(before,after))if a!=b}
    assert len(touched)==record['pages']
    edges=np.zeros((4,4,20,308,8),'u1')
    @lru_cache(26)
    def block(i):
        a=before[i];b=after[i]
        if not a[3]:return np.zeros((4,308,308),'u1')
        q=decoded(a[3]);r=decoded(b[3])if i in touched else q
        return np.stack((q[0],r[0],q[2],r[2]))
    for k,(a,b)in enumerate(zip(before,after)):
        row,col=divmod(k,20)
        assert a[:3]==b[:3],(tag,k,'non-crop section changed')
        if k in touched:
            oldCrop=decoded(a[-1]);newCrop=decoded(b[-1])
            assert np.array_equal(oldCrop[1],newCrop[1]),(tag,k,'margin distance')
            mask=oldCrop[0]!=newCrop[0]
            assert mask.any()
            assert np.all((oldCrop[0][mask]>=96)&(oldCrop[0][mask]<160))
            assert np.all(newCrop[0][mask]==64+(oldCrop[0][mask]&31))
            assert not np.any((newCrop[2]!=oldCrop[2])&~mask)
            stats['cells']+=int(mask[4:-4,4:-4].sum())
            stats['pages']+=1
        if col and (k in touched or k-1 in touched):
            compare(block(k-1)[:,:,-8:],block(k)[:,:,:8],stats,'page_')
        if row and (k in touched or k-20 in touched):
            compare(block(k-20)[:,-8:,:],block(k)[:,:8,:],stats,'page_')
        if col==0:edges[0,:,row]=block(k)[:,:,:8]
        if col==19:edges[1,:,row]=block(k)[:,:,-8:]
        if row==0:edges[2,:,col]=block(k)[:,:8,:].swapaxes(1,2)
        if row==19:edges[3,:,col]=block(k)[:,-8:,:].swapaxes(1,2)
    assert stats['cells']==record['cells']
    stats['districts']=1
    write(EDGE/(tag+'.z'),zlib.compress(edges.tobytes(),1))
    return stats

def shared(changed):
    @lru_cache(50)
    def data(x,y):
        file=EDGE/(name(x,y)+'.z')
        return np.frombuffer(zlib.decompress(file.read_bytes()),'u1').reshape(4,4,20,308,8)
    stats=collections.Counter()
    for x,y in sorted(changed,key=lambda p:(p[1],p[0])):
        for xx,yy,i in ((x-12000,y,0),(x,y-12000,2)):
            if (xx,yy)in changed:
                compare(data(x,y)[i],data(xx,yy)[i+1],stats,'block_')
                stats['edges']+=1
    return stats

def main():
    p=argparse.ArgumentParser();p.add_argument('--jobs',type=int,default=5)
    a=p.parse_args()
    totals=json.loads((STATS/'overall.json').read_bytes())
    EDGE.mkdir(exist_ok=True)
    changed={tuple(map(int,k.split('_')))for k in (STATS/'changed.list').read_text().split()}
    group=sorted(areas|original);stats=collections.Counter()
    start=time.monotonic()
    with ProcessPoolExecutor(a.jobs)as pool:
        for j,info in enumerate(pool.map(check,((key,totals['signature'])for key in group)),1):
            stats.update(info)
            if j%150==0 or j==len(group):stamp('verified',j,'of',len(group),'pages',stats['pages'],'elapsed',round(time.monotonic()-start))
    stats.update(shared(changed))
    assert stats['cells']==totals['counts']['cells'] and len(changed)==stats['districts']==totals['changed']
    stamp(stats)
    write(STATS/'verified.json',json.dumps(stats).encode())
    assert not stats['block_introduced'] and not stats['page_introduced']
if __name__=='__main__':main()
