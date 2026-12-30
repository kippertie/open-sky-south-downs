"""Work ahead only on complete survey districts. The fetcher retains
exclusive write access. This reader uses the local TIFF index read-only
and keeps an input stamp for an independent recheck after the final range.
"""
from terrain import *
from ceh import prepare
from math import floor,ceil
from rasterio.features import rasterize
from affine import Affine
import struct,zlib
from shapely.geometry import shape
STORE=SRC/'metrics/complete'
def pending(layer,requests):
    base=SRC/'ceh'
    idx=base/(layer+'.idx');tiff=base/(layer+'.tif')
    with idx.open('rb')as f:header=f.read(4700)
    tags={a:o for a,b,c,o in[struct.unpack_from('<HHQQ',header,208+20*i)for i in range(18)]}
    size=((tags[257]+255)//256,(tags[256]+255)//256)
    x,y=struct.unpack_from('<dd',header,tags[33922]+24)
    expected=np.memmap(idx,'<u4',mode='r',offset=tags[325],shape=size)
    counts=np.memmap(tiff,'<u4',mode='r',offset=tags[325],shape=size).copy()
    off=np.memmap(tiff,'<u8',mode='r',offset=tags[324],shape=size).copy()
    done=(off>0)&(counts==expected)&(off+counts<=tiff.stat().st_size)
    aim=rasterize(requests,out_shape=size,transform=Affine(256,0,x,0,-256,y),all_touched=True,dtype='uint8')
    waiting=(aim>0)&(expected>=1200)&~done
    # A requested range can include neighbouring blocks from a small gap.
    # Mark the full coalescing radius before and after every pending tile.
    # The 110-block split has no dependency on the local 12 km grid.
    padded=cv2.dilate(waiting.astype('u1').reshape(-1,1),np.ones((107,1),'u1')).reshape(size)
    stamp(layer,'outstanding',waiting.sum(),'compressed GB',round(expected[waiting].sum()/1e9,3))
    def component(i,j):
        a=max(0,floor((i-x-1000)/256));b=max(0,floor((y-j-13000)/256))
        c=max(0,ceil((i-x+13000)/256));d=max(0,ceil((y-j+1000)/256))
        zone=np.s_[b:d,a:c]
        return bool(padded[zone].any()),zlib.crc32(off[zone].tobytes()),zlib.crc32(counts[zone].tobytes())
    return {t:component(*t)for t in full}
def snapshot(tag,compare=()):
    STORE.mkdir(exist_ok=True,parents=True)
    requests=prepare(HOME.parent/'coverage/countries.geojson')
    requests_now=['phase3plus']
    if (SRC/'priority/phase4.geojson').is_file():requests_now.append('phase4')
    for item in requests_now:
        requests.extend((shape(e['geometry']),int(e['properties']['priority']))for e in json.loads((SRC/'priority'/(item+'.geojson')).read_bytes())['features'])
    a=pending('dtm',requests);b=pending('dsm',requests)
    source=areas|original
    ok={}
    for t in sorted(full):
        if a[t][0]or b[t][0]:continue
        if any(not path(*s).exists()for s in set(panes(*t))&source):continue
        ok[name(*t)]=list(a[t][1:]+b[t][1:])
    stamp('stable',len(ok),'of',len(full),'including',sum(name(*t)in ok for t in legacy),'original')
    old={}
    for past in compare:old.update(json.loads((STORE/(past+'.json')).read_bytes()))
    if old:
        change=[t for t,s in old.items() if s!=ok.get(t)]
        write(STORE/(tag+'.changed'),'\n'.join(change).encode())
        stamp('previous inputs',len(old),'different',len(change))
    write(STORE/(tag+'.json'),json.dumps(ok).encode())
    write(STORE/(tag+'.list'),'\n'.join(ok).encode())
    write(STORE/(tag+'.next'),'\n'.join(k for k,v in ok.items() if v!=old.get(k)).encode())
if __name__=='__main__':
    snapshot(sys.argv[1],sys.argv[2:])
