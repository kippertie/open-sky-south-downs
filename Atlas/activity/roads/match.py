"""Join transport survey tags to the actual simulator line work, even when a line
was merged from shorter sections, clipped or shifted for pilot-area kerbs.
Point distance is measured to the original OSM way. The flight code never
loads the intermediate data or searches for a nearest road at run time.
"""
from routes import *
import time,concurrent.futures,zlib,shapely as sh
from collections import defaultdict
import warnings
def stations(name):
    d=base/'layers'
    return [p for p in sorted(d.glob('osm_*')) if p.is_dir() and not p.name.endswith('.new') and (p/name).is_file()]
def lookup(cell):
    code,index=cell
    xi,yi=code%54,code//54
    e,n=64000+xi*12000,-4200+yi*12000
    name=f'{int(e)}_{int(n)}.z'
    ways=[{}, {}, {}];near=[]
    for sub in stations(name):
        with (sub/name).open('rb') as f:
            while size:=f.read(4):
                raw=zlib.decompress(f.read(struct.unpack('<I',size)[0]))
                i=0
                while i<len(raw):
                    ident,k,fl,w,length=struct.unpack_from('<qBBfI',raw,i)
                    i+=18
                    if (1<=k<=14 or 16<=k<=19) and not fl&2:
                        j=2 if k==16 else int(9<=k<=14)
                        ways[j].setdefault(ident,(k,fl,w,raw[i:i+length]))
                    i+=length
                assert i==len(raw)
    look=arrays[index]
    answer=np.zeros(len(look),outtype)
    for g,dct in enumerate(ways):
        use=np.flatnonzero(look['group']==g)
        if not(len(use) and dct):continue
        ident=np.fromiter(dct,dtype='i8')
        kinds,flags,width,wkb=zip(*dct.values())
        geom=sh.from_wkb(wkb)
        query=sh.points(look['x'][use],look['y'][use])
        # Use full OSM way precision, not the 2 m transport channel, for
        # one-way lanes and the orientation of paired railway tracks.
        (q,p),distance=sh.STRtree(geom).query_nearest(query,all_matches=False,max_distance=11.0,return_distance=True)
        if not len(q):continue
        j=use[q]
        rows=np.searchsorted(wayindex,ident[p])
        if not np.all(wayindex[rows]==ident[p]):raise ValueError('attribute index and source geometry disagree')
        v=waysource[rows]
        answer['distance'][j]=np.round(np.minimum(254,distance*20+1)).astype('u1')
        for k,field in enumerate(['ref','mph','lanes','flags','rel','tag','extra'],1):
            answer[field][j]=v['f'+str(k)]
        answer['way'][j]=ident[p]
        answer['width'][j]=np.round(np.minimum(255,np.array(width)[p]*10)).astype('u1')
        answer['bridge'][j]=np.array(flags)[p]&4
        if g==2:
            # Closely parallel, distinct rails. Infer British left-running
            # direction where a preferred direction is absent. Track-side
            # heuristics are ignored at crossings and the point of a turnout.
            qq,pp=sh.STRtree(geom).query(query,predicate='dwithin',distance=8.0)
            if len(qq):
                a1,b1=geom[pp],query[qq]
                distance=sh.distance(b1,a1)
                arc=sh.line_locate_point(a1,b1)
                pos=sh.get_coordinates(sh.line_interpolate_point(a1,arc))
                aa=sh.get_coordinates(sh.line_interpolate_point(a1,np.maximum(0.,arc-6)))
                bb=sh.get_coordinates(sh.line_interpolate_point(a1,arc+6))
                qsites=look[use[qq]]
                dx=bb[:,0]-aa[:,0];dy=bb[:,1]-aa[:,1]
                side=(pos[:,0]-qsites['x'])*qsites['dy']-(pos[:,1]-qsites['y'])*qsites['dx']
                para=np.abs(dx*qsites['dx']+dy*qsites['dy'])>.986*np.maximum(2.,np.hypot(dx,dy))
                ok=(distance>2.64)&(np.abs(side)>.93*distance)&para
                # Keep the nearest, ignoring any further pairs of tracks.
                o=np.flatnonzero(ok)[np.argsort(-distance[ok],kind='stable')]
                answer['pair'][use[qq[o]]]=np.where(side[o]>0,1,2)
            amount=sh.line_locate_point(geom[p],query[q])
            u=sh.get_coordinates(sh.line_interpolate_point(geom[p],np.maximum(0.,amount-3)))
            v=sh.get_coordinates(sh.line_interpolate_point(geom[p],amount+3))
            answer['reverse'][j]=((v[:,0]-u[:,0])*look['dx'][j]+(v[:,1]-u[:,1])*look['dy'][j]<0)
    return answer
outtype=np.dtype([('way','i8'),('ref','u2')]+[(z,'u1') for z in ['mph','lanes','flags','rel','tag','extra','width','bridge','reverse','distance','pair']])
def init():
    global arrays,waysource,wayindex
    arrays=np.load(C/'sites.npy',mmap_mode='r')
    waysource=np.load(C/'ways.npy',mmap_mode='r')
    wayindex=np.load(C/'keys.npy',mmap_mode='r')
def build():
    start=time.time()
    routes=surveys(sys.argv[1],sys.argv[2])
    batches=[]
    for idx,r in enumerate(routes):
        xy,a,n,u,dx,dy=r.samples()
        k=r.r['kind'][a]
        rec=np.rec.fromarrays([xy[:,0].astype('f4'),xy[:,1].astype('f4'),a,u.astype('f4'),dx,dy,np.select([k<=8,k==16],[0,2],1).astype('u1'),k.astype('u1'),np.full(len(a),idx,'u1')],names='x,y,index,s,dx,dy,group,kind,area')
        batches.append(rec)
        print('Samples',r.name,len(rec),flush=True)
    allp=np.concatenate(batches)
    np.save(C/'sites.npy',allp)
    np.save(C/'keys.npy',np.load(C/'ways.npy',mmap_mode='r')['f0'].astype('i8'))
    code=((allp['x']-64000)//12000+54*((allp['y']+4200)//12000)).astype(int)
    order=np.argsort(code,kind='stable')
    keys,first=np.unique(code[order],return_index=True)
    ix=np.split(order,first[1:])
    cells=list(zip(keys,ix))
    data=np.zeros(len(code),outtype)
    with concurrent.futures.ProcessPoolExecutor(max_workers=4,initializer=init)as pool:
        for i,(row,(cell,ind))in enumerate(zip(pool.map(lookup,cells,chunksize=2),cells)):
            data[ind]=row
            if i%150==0:print(i,'of',len(ix),'blocks',round(time.time()-start,1),'s',flush=True)
    for j,r in enumerate(routes):
        for g in range(3):
            q=(allp['area']==j)&(allp['group']==g)
            at=data['distance'][q]
            print(r.name,g,'matched',np.count_nonzero(at),'of',len(at),'%',round(100*(at>0).mean(),3),'more than 2 m',np.count_nonzero(at>41),flush=True)
    np.save(C/'match.npy',data)
    print('Done',round(time.time()-start,1))
if __name__=='__main__':build()
