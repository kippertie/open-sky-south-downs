"""Complete the visibility-selected English ground and canopy extension.

Preload a bounded part of the larger surface raster to balance the two
layers. Use the archive's original validated compressed strips and the same
offsets when assembling later. Do not open the active TIFF for writing
until its earlier collector has finished and the writer lock is free.
"""
import numpy as np,cv2,requests,zlib,hashlib,os,time,sys,shutil,json,argparse,fcntl
from pathlib import Path
from .view_extension import prediction,base,prepare,shape,Local
from .terrain import HOME,write,stamp,SRC
from ceh import pull

early=base/'balance'
def client():
    s=requests.Session()
    s.headers['User-Agent']='OpenSkyGB/1.0 (UKCEH COG subsetting for recreational simulation)'
    return s

def polygons(file):
    return [(shape(e['geometry']),int(e['properties']['priority']))
        for e in json.loads((base/file).read_bytes())['features']]

def cached(job):
    _,_,i,j,x,y=job
    return early/f'{i}_{j}_{x}_{y}.dsm'

def validate(table,job,raw):
    _,_,k,end,x,y=job
    assert len(raw)==y-x
    for i in range(k,end):
        a=int(table.src.ravel()[i])-x
        b=a+int(table.sz.ravel()[i])
        if not 0<=a<b<=len(raw) or len(zlib.decompress(raw[a:b]))!=262144:
            raise ValueError(('invalid compressed tile',i))

def balance(queue,table,cap=12.9e9):
    assert table.kind=='dsm'
    early.mkdir(exist_ok=True)
    t=time.monotonic();last=0;total=0;done=0
    s=client()
    jobs=[]
    for job in queue:
        if total+(job[-1]-job[-2])>cap:break
        total+=job[-1]-job[-2];jobs.append(job)
    stamp('buffer',len(jobs),'ranges',round(total/1e9,3),'GB')
    for i,job in enumerate(jobs,1):
        f=cached(job)
        if f.is_file():
            validate(table,job,f.read_bytes())
        else:
            if shutil.disk_usage(base).free<175e9:raise IOError('scratch reserve')
            time.sleep(max(0,.82-(time.monotonic()-last)))
            last=time.monotonic()
            raw=pull(s,'dsm',*job[-2:])
            validate(table,job,raw)
            write(f,raw)
        done+=f.stat().st_size
        if i==1 or i%40==0 or i==len(jobs):
            stamp('cached',i,'/',len(jobs),round(done/1e9,3),'GB',round(time.monotonic()-t),'s')
    write(early/'complete.json',json.dumps(dict(count=len(jobs),bytes=done)).encode())

def complete(kind,queue,table,pre,extra):
    assert kind in ('dtm','dsm')
    # The earlier transfer has exclusive write access. A failure to
    # acquire this lock leaves the destination entirely unchanged.
    target=Local(base/'ceh',kind,client())
    assert not target.jobs(pre,275000),'finish the previous survey first'
    if kind=='dsm':assert (early/'complete.json').is_file()
    pending=target.jobs(extra,275000)
    requested=set(pending)
    # The old directories and the projection must agree. A partial resume may
    # split a group, in which case it can use a fresh range.
    size=sum(y-x for *_,x,y in pending)
    assert size<=sum(y-x for *_,x,y in queue)+2.e6
    assert size<=27.e9
    t=time.monotonic();last=0;total=0;online=0;copies=0
    for i,job in enumerate(pending,1):
        if shutil.disk_usage(base).free<175e9:raise IOError('scratch reserve')
        _,_,k,end,x,y=job
        f=cached(job)
        if kind=='dsm' and f.is_file():
            data=f.read_bytes()
            validate(table,job,data)
            target.file.seek(0,2)
            start=target.file.tell()
            assert target.file.write(data)==len(data)
            sl=slice(k,end)
            target.cnt.ravel()[sl]=target.sz.ravel()[sl]
            target.off.ravel()[sl]=target.src.ravel()[sl]-x+start
            total+=len(data);copies+=1
        else:
            time.sleep(max(0,.48-(time.monotonic()-last)))
            last=time.monotonic()
            n=target.save(job)
            online+=n;total+=n
        if i==1 or i%50==0 or i==len(pending):
            target.cnt.flush();target.off.flush()
            stamp(kind,i,'/',len(pending),'cached',copies,'total',round(total/1.e9,3),'GB',
                  round(online/1.e6/max(.01,time.monotonic()-t),2),'MB/s')
    assert not target.jobs(extra,275000)
    target.file.close()
    write(base/('ready.'+kind),json.dumps(dict(added=total,network=online,buffered=copies)).encode())

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('operation',choices=['balance','dtm','dsm','estimate'])
    op=parser.parse_args().operation
    pre=prepare(HOME.parent/'coverage/countries.geojson')+polygons('phase5.geojson')
    extra=polygons('phase6.geojson')
    table={kind:prediction(kind,pre)for kind in ('dtm','dsm')}
    queue={k:Local.jobs(t,extra,275000)for k,t in table.items()}
    expected=sum(y-x for v in queue.values() for *_,x,y in v)
    assert expected==json.loads((base/'phase6.budget').read_bytes())['expected_bytes'] and expected<46e9
    if op=='balance':balance(queue['dsm'],table['dsm'])
    elif op!='estimate':complete(op,queue[op],table[op],pre,extra)
if __name__=='__main__':main()
