"""Give the image pair aprons one owner, including shared corners.

Interior samples are never blended. An owner keeps its own independent
sample. Only repeat pixels outside its neighbour's 12 km square change.
"""
from .exposure import *
def slices(x,y):
    for j in range(2):
        b=1200*j
        yield (x,y+12000*j,0),np.s_[b:b+8,8:-8],np.s_[4-j*4:8-j*4,:]
        yield (x+12000*j,y,1),np.s_[8:-8,b:b+8],np.s_[:,4-j*4:8-j*4]
        for i in range(2):
            a=1200*i
            yield (x+12000*i,y+12000*j,2),np.s_[b:b+8,a:a+8],np.s_[4-j*4:8-j*4,4-i*4:8-i*4]
def join(dst,complete=True):
    files={tuple(map(int,p.stem.split('_'))):p for p in dst.glob('*.fell')}
    assert set(files)<=ALL
    if complete:assert set(files)==ALL
    # Sorted order also defines which valid apron to trust if a corner's
    # owner lies offshore, beyond the mapped set.
    boundary={}
    touched=0;count=0
    for x,y in sorted(files):
        q=check(files[x,y],x,y)
        for key,region,core in slices(x,y):
            side=boundary.setdefault(key,q[region].copy())
            side[core]=q[region][core]
    for x,y in sorted(files):
        f=files[x,y]
        q=check(f,x,y)
        a=q.copy()
        for key,region,core in slices(x,y):
            a[region]=boundary[key]
        if np.array_equal(q,a):continue
        assert np.array_equal(a[4:-4,4:-4],q[4:-4,4:-4])
        raw=a[::-1].tobytes()
        layer=zlib.compress(raw,4)
        data=HEAD.pack(b'OSFELL01',x,y,len(layer),zlib.crc32(raw))+layer
        write(f,data)
        rec=SRC/'exposure'/dst.parent.name/(name(x,y)+'.json')
        stat=json.loads(rec.read_text());stat['size']=len(data);stat['joined']=True
        write(rec,json.dumps(stat).encode())
        touched+=1;count+=np.count_nonzero(a!=q)
    stamp('shared survey edges',len(files),'blocks',touched,'aprons changed',count,'samples matched')
if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('--trial',action='store_true')
    a=p.parse_args()
    join((M.parent/'patch'if a.trial else M)/'Surface',not a.trial)

