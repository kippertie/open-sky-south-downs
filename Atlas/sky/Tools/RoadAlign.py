"""Align the traffic centre lines to the carriageways visible in Reach.bin.

Run after Journeys.py. Pass its file, the simulator's Data directory, then
a new output directory. Paths, rail, boats and the launch areas are separate.
Only the older southern survey uses OS generalised road strokes. Re-centre
matching through-roads against that pavement, retaining a left lane for
each stream of a divided road. Do not fill an unmapped estate with cars.
"""
from pathlib import Path
import sys,zlib,struct,collections
import numpy as np
from scipy.ndimage import gaussian_filter1d,maximum_filter1d,minimum_filter1d
import cv2

hdr=struct.Struct('<BBHIf')
def read(path):
    with path.open('rb') as f:
        magic,n=struct.unpack('<8sI',f.read(12));assert magic==b'SDMOVE01'
        for i in range(n):
            kind,one,count,seed,length=hdr.unpack(f.read(12))
            pts=np.frombuffer(f.read(count*8),'<f4').reshape(count,2)
            yield kind,one,seed,pts,length
        assert not f.read(1)

def stations(poly):
    chain=np.r_[0.,np.cumsum(np.hypot(*np.diff(poly.astype(float),axis=0).T))]
    s=np.linspace(0.,chain[-1],int(np.ceil(chain[-1]/4.))+1)
    def at(v):return np.column_stack([np.interp(v,chain,z) for z in poly.T]).astype('f4')
    v=at(s+3.4)-at(s-3.4)
    side=np.column_stack((v[:,1],-v[:,0]))/np.maximum(.2,np.hypot(*v.T)[:,None])
    return at(s),side

def survey(root):
    # All coordinates below index the existing two-metre raster.
    with (root/'Reach.bin').open('rb') as f:
        m,w,h=struct.unpack('<8sII',f.read(16))
        assert (m,w,h)==(b'SDREACH1',180,67)
        meta=np.frombuffer(f.read(w*h*12),'<u4').reshape(h,w,3)
        offsets=np.r_[0,np.cumsum(meta[:,:,0].flatten())].astype('i8')+f.tell()
        def fetch(i,j):
            at=j*w+i
            f.seek(offsets[at]);data=zlib.decompress(f.read(int(meta[j,i,0])))
            n=308*308
            road=np.frombuffer(data,dtype='u1',count=n,offset=n).reshape(308,308)[4:-4,4:-4]
            return road
        # A 10-tile row block, with a gutter on every edge. No full-size
        # 2 m raster or editor exports need to remain on disk.
        for sy in range(0,h,10):
            for sx in range(0,w,15):
                ex,ey=min(w,sx+15),min(h,sy+10)
                x0,y0=max(0,sx-1),max(0,sy-1)
                x1,y1=min(ex+1,w),min(ey+1,h)
                def make():
                    out=np.empty(((y1-y0)*300,(x1-x0)*300),'u1')
                    for j in range(y0,y1):
                        for i in range(x0,x1):
                            x,y=(i-x0)*300,(j-y0)*300
                            out[y:y+300,x:x+300]=fetch(i,j)
                    return out
                yield sy//10*12+sx//15,np.array([x0*600-42000,y0*600-16200],dtype='f4'),make

def measure(root,p,side,k,one):
    x,y=p.T
    southern=(y<24000)&~((x>=0)&(x<=24000)&(y>=0)&(y<=9000))
    bins=(np.floor((y+16200)/6000)*12+np.floor((x+42000)/9000)).astype('i4')
    order=np.argsort(bins)
    first=np.searchsorted(bins[order],np.arange(7*12+1))
    align=np.zeros(len(x),'f4')
    live=np.ones(len(x),'f4')
    left=np.zeros(len(x),'f4')
    trust=np.zeros(len(x),'f4')
    # Pixel centres across the highway from left to right.
    dy=np.arange(-16.,16.1,1.,dtype='f4')
    for b,offset,make in survey(root):
        rows=order[first[b]:first[b+1]]
        rows=rows[southern[rows]]
        if not len(rows):continue
        raster=make()
        for start in range(0,len(rows),15000):
            idx=rows[start:start+15000]
            a=p[idx]-offset;v=side[idx];section=k[idx];dual=(one[idx]>0)&(section<=3)
            sample=(a[:,None,:]+dy[None,:,None]*v[:,None,:])*.5
            u=np.clip(sample[:,:,0].astype('i4'),0,raster.shape[1]-1)
            v0=np.clip(sample[:,:,1].astype('i4'),0,raster.shape[0]-1)
            g=raster[v0,u]
            # Suppress railway ballast and taxiway/parking surfaces. A
            # central patch of pavement alone is weak evidence of a bend.
            main=(g>=147)&(g!=210)&(g!=225)
            weight=np.where(main,np.minimum(1.,g/190.),np.where((g>74)&(g!=104)&(g!=138),.3,0.))
            # Pick the closest continuous section, without averaging across
            # a gap to an unrelated parallel side road.
            reach=np.where(dual,13.,np.where(section<=5,7.,np.where(section<8,5.5,3.75)))
            ok=(abs(dy)[None,:]<=reach[:,None])
            best=np.argmin(np.where(ok&main,abs(dy)[None,:]-.003*g,60.),axis=1)
            chosen=dy[best]
            ix=np.arange(len(idx))
            hit=main[ix,best]&ok[ix,best]
            gaps=np.cumsum(weight<.1,axis=1)
            lane=(gaps==gaps[ix,best,None])&hit[:,None]&(weight>0)
            masses=lane*weight
            width=np.sum(masses,axis=1)
            centre=np.sum(masses*dy,axis=1)/np.maximum(width,.1)
            # At junctions use the neighbouring cuts. A single missing
            # cut in a narrow road should not interrupt its traffic.
            valid=hit&(width>=2.15)&(width<=19.)&(abs(centre)<=reach+1.)
            valid&=~((section<5)&(width<3.)&(abs(centre)>4.))
            # Retain the original position on broad, individually drawn
            # carriageways. Shared wide strokes need a lane on each side.
            allowance=np.where(dual,2.,np.where(section<=5,1.25,.88))
            centre=np.sign(centre)*np.maximum(0.,abs(centre)-np.where(dual,.26,np.maximum(0.,.5*width-allowance-1.3)))
            align[idx]=np.where(valid,centre,0.)
            trust[idx]=valid
            left[idx]=np.where(dual&valid,np.clip(.32*width,1.14,2.85),0.)
            live[idx]=np.any((abs(dy)[None,:]<=2.)&(g>76)&(g!=104),axis=1)|valid
    return align,trust,live,left,southern


record=np.dtype([('x','<f4'),('y','<f4'),('weight','u1'),('left','u1')])
def build(source,data,target):
    target.mkdir(exist_ok=True,parents=True)
    paths=list(read(source))
    indices=[];pts=[];sides=[];k=[];one=[]
    total=0
    for kind,direction,seed,poly,length in paths:
        if kind>8 or poly[:,1].min()>=24000:
            indices.append(None);continue
        a,b=stations(poly)
        pts.append(a);sides.append(b)
        indices.append(slice(total,total+len(a)));total+=len(a)
        k.extend([kind]*len(a));one.extend([direction]*len(a))
    print('Carriageway samples',total,flush=True)
    p=np.vstack(pts);side=np.vstack(sides);k=np.array(k,'u1');one=np.array(one,'u1')
    del pts,sides
    align,trust,live,left,south=measure(data,p,side,k,one)
    print('Measured',trust.sum(),'cross sections, including',int((left>0).sum()),'divided road cuts',flush=True)
    done=0;out=[];lengthBy=collections.Counter();skip=collections.Counter()
    for (kind,direction,seed,poly,length),idx in zip(paths,indices):
        if idx is None:
            out.append(hdr.pack(kind,direction,len(poly),seed,length)+poly.tobytes());done+=len(poly);continue
        # Smooth only the displacement. Weight every observation by the
        # reliability of the cross section. Keep genuine tight corners.
        gain=trust[idx]
        sigma=5.3 if direction and kind<=3 else 2.75 if kind<=5 else 1.77
        def smooth(v):return gaussian_filter1d(v,sigma,mode='nearest')
        w=smooth(gain)
        strength=np.clip(w/.58,0,1)/np.maximum(.11,w)
        u=smooth(align[idx])*strength
        rawLeft=(.65 if kind<=2 else .02) if direction else (1.64 if kind<=3 else 1.36 if kind<=5 else .27 if kind==8 else 1.04)
        offset=rawLeft+(smooth(left[idx])*strength-rawLeft)*np.clip(smooth((left[idx]>0).astype('f4'))*2.,0.,1.)
        q=p[idx]+u[:,None]*side[idx]
        # Close tiny raster cracks between road strokes and over bridges.
        # Gate a longer mismatch in the 28 metres *before* the gap.
        open0=live[idx]
        count=9 if kind<4 else 5 if kind<8 else 3
        good=minimum_filter1d(maximum_filter1d(open0,count,mode='nearest'),count,mode='nearest')
        n=len(q)
        pos=np.arange(n)
        back=pos-np.maximum.accumulate(np.where(good==0,pos,-1000))
        front=np.minimum.accumulate(np.where(good==0,pos,100000)[::-1])[::-1]-pos
        fade=np.clip(np.minimum(back,front)/(8. if kind<=3 else 5.),0.,1.)
        weight=np.rint(255.*fade*fade*(3.-2.*fade)).astype('u1')
        # Reduce long straights without discarding the opacity ramps.
        traced=cv2.approxPolyDP(q,.148,False).reshape(-1,2)
        lookup={tuple(pt):j for j,pt in enumerate(q)}
        keep=np.zeros(len(q),bool);keep[[lookup[tuple(pt)] for pt in traced]]=True
        keep[0]=keep[-1]=True
        ramp=(weight[1:]!=weight[:-1])|(abs(np.diff(offset))>.16)
        keep[1:]|=ramp;keep[:-1]|=ramp
        keep[::24]=True
        ids=np.where(keep)[0]
        # No zero-length edges or unsupported coordinates at the seam.
        goodShape=(q[:,0]>-41999.)&(q[:,0]<65999.)&(q[:,1]>-15999.)&(q[:,1]<44399.)&((q[:,1]<23999.)|(q[:,0]<-13201.))
        q[~goodShape]=p[idx][~goodShape]
        ix=ids[np.r_[True,np.hypot(*np.diff(q[ids],axis=0).T)>.19]]
        if len(ix)<2:raise ValueError('Invalid centreline')
        distances=np.hypot(*np.diff(q[ix],axis=0).T)
        assert np.min(distances)>.1 and np.max(distances)<130 and len(ix)<65536
        buf=np.empty(len(ix),record)
        buf['x'],buf['y']=q[ix].T
        buf['weight']=weight[ix]
        buf['left']=np.rint(offset[ix]*64).astype('u1')
        done+=len(buf);total=float(distances.sum())
        assert total>=40.
        lengthBy[kind]+=total
        skip[kind]+=np.sum(distances[weight[ix][:-1]<1])
        out.append(hdr.pack(kind,direction|2,len(buf),seed,total)+buf.tobytes())
    print('Output',len(out),'journeys',done,'control points')
    for kind in range(1,9):print('Road class',kind,round(lengthBy[kind]/1000,1),'km, suppressed',round(skip[kind]/1000,1),'km')
    (target/'Journeys.bin').write_bytes(struct.pack('<8sI',b'SDMOVE02',len(out))+b''.join(out))
if __name__=='__main__':build(*map(Path,sys.argv[1:4]))
