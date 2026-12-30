"""Decode the installed bare-earth and canopy streams. Reconstruct each
signed horizontal difference with uint16 arithmetic, and independently
compare shared samples across 600 m pages and 12 km files. Reuse checks
only when the input's serial, file time and byte count are unchanged.
"""
from .native import *
from concurrent.futures import ProcessPoolExecutor,as_completed
from collections import Counter

def overlap(a,b):
    if a is None or b is None:return (0,0,0,0)
    paired=(a>0)&(b>0)
    if not np.any(paired):return (0,0,0,0)
    d=np.abs(a.astype('i4')-b.astype('i4'))
    d[~paired]=0
    return (1,int(paired.sum()),int(np.count_nonzero(d)),int(d.max()))
def add(c,v):
    c['pages_joined']+=v[0];c['shared_nodes']+=v[1];c['disagreement']+=v[2]
    c['peak_delta']=max(c['peak_delta'],v[3])
def validate(task):
    f,cache,force=task
    stat=f.stat();tag=np.array([stat.st_ino,stat.st_mtime_ns,stat.st_size,3],'<i8')
    dst=cache/(f.stem+'.npz')
    if not force and dst.is_file():
        with np.load(dst,allow_pickle=False)as old:
            if np.array_equal(old['tag'],tag):return f.stem,False
    x,y,lens=directory(f)
    counters=Counter(bytes=stat.st_size)
    bounds=np.zeros((4,20,601),'<u2');valid=np.zeros(400,'<u4');canopy=np.zeros_like(valid)
    wrong=[]
    north=[None]*20
    with f.open('rb')as reader:
        reader.seek(HEADER)
        for k,count in enumerate(lens):
            i=k%20;j=k//20
            if i==0:left=None
            if not count:
                north[i]=None;left=None;continue
            part=reader.read(count)
            if len(part)!=count:raise ValueError((f,k))
            raw=zlib.decompress(part)
            if len(raw)!=PAYLOAD:raise ValueError((f,k,len(raw)))
            g=np.frombuffer(raw,'<u2',count=601*601).reshape(601,601).cumsum(1,dtype='<u2')
            v=np.frombuffer(raw,'u1',offset=2*601**2).reshape(600,600)
            valid[k]=np.count_nonzero(g[:-1,:-1]);canopy[k]=np.count_nonzero(v)
            if not valid[k]:raise ValueError((f.name,k,'empty surface'))
            counters['peak_code']=max(counters['peak_code'],int(g.max()))
            counters['pages']+=1;counters['trees']+=int(np.count_nonzero(v>13))
            if i==0:bounds[0,j]=g[:,0]
            if j==0:bounds[1,i]=g[0]
            if i==19:bounds[2,j]=g[:,-1]
            if j==19:bounds[3,i]=g[-1]
            for direction,e in enumerate((overlap(left,g[:,0]),overlap(north[i],g[0]))):
                add(counters,e)
                if e[2]:wrong.append([i,j,direction,*e])
            left=g[:,-1].copy();north[i]=g[-1].copy()
        assert not reader.read(1)
    counters['terrain']=int(valid.sum());counters['vegetation']=int(canopy.sum())
    buf=io.BytesIO()
    np.savez(buf,tag=tag,counts=json.dumps(counters),edges=bounds,coverage=valid,returns=canopy,
        differences=np.asarray(wrong,'i4'))
    write(dst,buf.getvalue())
    return f.stem,True
def main():
    p=argparse.ArgumentParser()
    p.add_argument('--jobs',type=int,default=4)
    p.add_argument('--force',action='store_true')
    p.add_argument('--prepare',action='store_true',help='Check the available blocks but do not publish national coverage until the final pass')
    p.add_argument('--source',type=Path,default=OUT.parent/'Ridges')
    a=p.parse_args()
    logs=SRC/'metrics'/('verify_'+a.source.parent.name);logs.mkdir(parents=True,exist_ok=True)
    todo=sorted(a.source.glob('*.fine'));t0=time.monotonic()
    index_data=(a.source/'Index.bin').read_bytes()
    label,blocks,npages=struct.unpack_from('<8sII',index_data)
    assert label==b'OSHILL01' and blocks*8+16==len(index_data)
    requested=set(struct.iter_unpack('<ii',index_data[16:]));assert len(requested)==blocks
    ran=0
    with ProcessPoolExecutor(max_workers=a.jobs)as pool:
        fut=[pool.submit(validate,(f,logs,a.force))for f in todo]
        for i,t in enumerate(as_completed(fut),1):
            _,changed=t.result();ran+=int(changed)
            if i%50==0 or i==len(todo):stamp('verified',i,'/',len(todo),'decoded now',ran,'seconds',round(time.monotonic()-t0))
    if a.prepare:return
    ledger=Counter();loaded=set();right={};rows={};faults={}
    coverage=np.zeros((1700,1080),'u4');returns=np.zeros_like(coverage)
    keys=[tuple(map(int,f.stem.split('_')))for f in todo]
    for x,y in sorted(keys,key=lambda q:(q[1],q[0])):
        k=name(x,y)
        with np.load(logs/(k+'.npz'))as z:
            c=json.loads(str(z['counts']));b=z['edges']
            if c.get('pages',0):loaded.add((x,y))
            for s,n in c.items():
                if s in ('peak_code','peak_delta'):ledger[s]=max(ledger[s],n)
                else:ledger[s]+=n
            if len(z['differences']):faults[k]=z['differences'].tolist()
            for dim,adj in enumerate((right.pop((x,y),None),rows.pop((x,y),None))):
                if adj is None:continue
                for u,(old,new) in enumerate(zip(adj,b[dim])):
                    result=overlap(old,new)
                    add(ledger,result)
                    if result[2]:faults.setdefault(k,[]).append([u,-1,dim,*result])
            right[(x+12000,y)]=b[2];rows[(x,y+12000)]=b[3]
            i,j=slot(x,y)
            coverage[j:j+20,i:i+20]=z['coverage'].reshape(20,20)
            returns[j:j+20,i:i+20]=z['returns'].reshape(20,20)
    assert requested==loaded and npages==ledger['pages']
    report=dict(blocks=len(loaded),**ledger,bad_blocks=len(faults))
    stamp('native coverage',report)
    write(logs/'adjacency.json',json.dumps(dict(totals=report,blocks=faults)).encode())
    b=io.BytesIO();np.savez_compressed(b,terrain=coverage,vegetation=returns);write(logs/'coverage.npz',b.getvalue())
    if ledger['peak_delta']>2:raise ValueError('survey discontinuity')
if __name__=='__main__':main()
