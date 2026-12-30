"""Pack the anonymous driveway and garden evidence alongside the fitted homes.

Decimetres relative to each 600 m page. A 9 m apron on rectangles makes
drives continuous across edges. Gates and entrances are shared in a 30 m
apron, allowing matching against a wall on a neighbouring page. Trees are
owned only once. No source identifier travels with a ground detail.
"""
import argparse,sqlite3,struct,zlib
from pathlib import Path
from contextlib import closing
import numpy as np
from ...terrain import SRC,full,write,stamp

WEST,SOUTH=64000,-4200
COLS,ROWS=1080,1700
BASE=SRC.parent
HT=struct.Struct('<8sIIII')
DT=np.dtype([('x','<u2'),('y','<u2'),('a','<u2'),('l','u1'),('flags','u1')])
DI=np.dtype([('id','<u4'),('drives','<u2'),('doors','<u2'),('gates','<u2'),('trees','<u2'),('stones','<u2'),('walls','<u2'),('kiosks','<u2'),('boxes','<u2')])

def gather():
    cells=np.zeros((ROWS//20,COLS//20),bool)
    for x,y in full:cells[(y-SOUTH)//12000,(x-WEST)//12000]=True
    with closing(sqlite3.connect((SRC/'roofs/grounds/grounds.sqlite3').resolve().as_uri()+'?mode=ro&immutable=1',uri=True))as db:
        parts=[]
        cursor=db.execute('select e,n,angle,length,width,kind,material from rect order by id')
        while rows:=cursor.fetchmany(100000):
            e,n,h,l,w,k,m=np.asarray(rows,dtype=np.int32).T
            x=e-WEST*10;y=n-SOUTH*10
            i=x//6000;j=y//6000
            pad=np.choose(k-1,[90,300,300,0])
            assert (l.max()<=80 and w.max()<=63 and k.min()>=1 and k.max()<=4 and m.max()<=3)
            for dx in [0,-1,1]:
                for dy in [0,-1,1]:
                    a=i+dx;b=j+dy
                    u=x-6000*a;v=y-6000*b
                    ok=(u>=-pad)&(v>=-pad)&(u<6000+pad)&(v<6000+pad)&(a>=0)&(b>=0)&(a<COLS)&(b<ROWS)
                    ix=np.flatnonzero(ok)
                    if not len(ix):continue
                    ix=ix[cells[b[ix]//20,a[ix]//20]]
                    if not len(ix):continue
                    ids=a[ix]+b[ix]*COLS
                    records=np.empty(len(ix),DT)
                    records['x']=u[ix]+300;records['y']=v[ix]+300
                    records['a']=h[ix]%18000;records['l']=l[ix];records['flags']=w[ix]+64*m[ix]
                    parts.append((ids*8+k[ix]-1,records))
    return np.concatenate([p[0]for p in parts]),np.concatenate([p[1]for p in parts])
def bake(dest):
    from .village import hints
    codes,records=gather()
    civic,h=hints()
    codes=np.concatenate((codes,civic));records=np.concatenate((records,h))
    order=np.argsort(codes.astype('i8')*6600+records['x'],kind='stable')
    counts=np.bincount(codes,minlength=8*COLS*ROWS).reshape(-1,8)
    pages=np.flatnonzero(counts.sum(axis=1))
    assert counts.max()<=65535
    digest=np.empty(len(pages),DI)
    digest['id']=pages
    for i,name in enumerate(DI.names[1:]):digest[name]=counts[pages,i]
    body=digest.tobytes()+records[order].tobytes()
    head=HT.pack(b'OSLOT002',len(pages),len(records),zlib.crc32(body),0)
    dest.parent.mkdir(exist_ok=True,parents=True)
    write(dest,head+body)
    stamp(len(pages),'garden pages',len(records),'records',counts.sum(axis=0),'maximum',counts.max(axis=0))
def check(dest):
    data=dest.read_bytes()
    sig,n,k,crc,res=HT.unpack_from(data)
    assert sig==b'OSLOT002'and n<=COLS*ROWS and not res
    assert zlib.crc32(data[HT.size:])==crc and len(data)==HT.size+n*DI.itemsize+k*DT.itemsize
    index=np.frombuffer(data,count=n,dtype=DI,offset=HT.size)
    assert np.all(index['id'][1:]>index['id'][:-1])and max(index['id'])<COLS*ROWS
    items=np.frombuffer(data,count=k,dtype=DT,offset=HT.size+n*DI.itemsize)
    assert max(items['x'])<6600 and max(items['y'])<6600 and max(items['a'])<18000
    counts=np.column_stack([index[key]for key in DI.names[1:]])
    assert counts.sum()==k
    kind=np.repeat(np.tile(np.arange(8),len(index)),counts.ravel())
    for i in range(8):
        a=items[kind==i]
        if i==0:assert a['l'].min()>=3 and a['l'].max()<=80 and (a['flags']&63).min()>=15 and (a['flags']&63).max()<=60
        elif i<4:
            n=30 if i==3 else 12
            assert (a['l']==n).all()and(a['flags']==n).all()and not a['a'].any()
        elif i==4:assert a['l'].min()>=41 and a['l'].max()<=163
        elif i==5:assert a['l'].min()>=4 and a['l'].max()<=54
        elif i==6:assert np.isin(a['l'],[2,6,8]).all()
        elif i==7:assert np.isin(a['l'],[1,2]).all()
    assert counts.sum(axis=1).max()<16384
    stamp(dest.name,'verified',len(data),'bytes',hex(crc))
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--trial',action='store_true');p.add_argument('--verify',action='store_true')
    cfg=p.parse_args();out=BASE/('stage'if cfg.trial else 'pack')/'Houses/Plots.bin'
    if not cfg.verify:bake(out)
    check(out)

