"""Cartographic controls for colour at soaring heights.
No place names or feature identifiers are written to image tiles.
"""
from ..terrain import HOME,SRC,OLD,rect,intersects,panes,name,full
from .format import STAGE,PACK
from bake.maps import read,axes
from .. import fields,landuse,turf
from ..turf.ground import combine
from ..houses.observed import painter
import cv2,numpy as np,shapely as sh
from functools import lru_cache
from pathlib import Path
import zlib,math
# Palette in paint.hpp. Broad designations are under more specific surfaces.
GROUND=[
    (1,['farmland',33]),(2,['meadow',32]),(3,['residential']),(4,['industrial','commercial','retail','brownfield','power']),
    (5,['port','storage']),(6,['railway']),(7,['farmyard',35]),(8,['recreation','park','golf','cemetery']),
    (9,['garden']),(10,['grass',31]),(11,['allotments',34]),(12,['orchard',37]),
    (13,['heath','moorland',47]),(14,['scrub',48]),(15,['marsh','wetland']),
    (16,['woodland',70,'mixed_woodland']),(17,['broadleaf']),(18,['conifer']),(19,['quarry','landfill','construction']),
    (20,['earth']),(21,['bare_rock',49]),(22,['sports','pitch']),(23,['parking',44]),(24,['gravel']),
    (25,['paved','road','footway','civic_square']),(26,['solar',45]),(27,['sand','beach']),(28,['mud',79]),(29,['shingle']),
    (30,['water',73,46]),(31,[71,72])]
# Values on one separate plane. Mapped runways outside the soaring field
# collection continue to show up, e.g. regional commercial airports.
TURF=[(1,['airfield',40,'strip_green','strip_restore']),(2,['mown','strip_grass']),(3,[41,'strip_apron']),
      (4,['runway','strip_tarmac','strip_taxiway']),(5,['strip_concrete']),
      (6,['strip_gravel']),(7,['strip_disputed']),(8,['strip_marks'])]
ROADS=[0,10.8,8.3,7.7,6.5,5.8,5.1,5.3,3.3,2.65,2.2,2.5,1.38,1.05,1.8,1.2,3.16,6.,5.5,5.2]
LANE=[0,6,6,5,5,4,4,4,3,2,2,2,1,1,1,1,7,6,5,5]
@lru_cache(2)
def reference_buildings(path,stamp,tintstamp):
    """Use the same central Downs outlines as Ridge.hpp, after amendments.
    These plans deliberately have no counterparts in the regular .roof files.
    """
    from ..houses.downs import legacy_items,record0
    import struct
    src=legacy_items()
    data=path.read_bytes()
    tag,count,num=struct.unpack_from('<8sII',data)
    assert tag==b'OSRIDG02' and count==len(src) and len(data)==16+record0.size*num
    boxes=[];amended=set()
    for i,e,n,a,l,w,flags,h,rise,wall,cover,shape,family,k,use,floors in record0.iter_unpack(data[16:]):
        assert i<len(src) and min(l,w)>0
        amended.add(i)
        boxes.append((e+502000,n+108000,a,l,w,use,h*.1,rise*.1,cover,family,k,flags,(shape<<3)+floors))
    for i,t in enumerate(src):
        if i in amended or min(t.l,t.w)<.2:continue
        boxes.append((t.x,t.y,t.angle,t.l,t.w,t.use,0,0,0,i%65536,0,0,(t.meta[4]<<3)+t.meta[1]))
    tint=np.zeros((len(boxes),3))
    tint[:num]=painter(path.with_suffix('.tint'),[num]+[0]*399,502000,108000,data)
    return np.column_stack([np.asarray(boxes,dtype='f8'),tint])
def vertices(x,y,c,s,l,w):
    shift=np.array([[-.5,-.5],[.5,-.5],[.5,.5],[-.5,.5]])
    du=shift[None,:,0]*l[:,None];dv=shift[None,:,1]*w[:,None]
    return sh.polygons(np.dstack([x[:,None]+c[:,None]*du-s[:,None]*dv,y[:,None]+s[:,None]*du+c[:,None]*dv]))
class Sheet:
    def __init__(self,x,y,trial=False):
        self.x=x;self.y=y
        db,src=read(HOME/'layers',x,y)
        self.layers={k:sh.STRtree(s[0])for k,s in db.items() if k>30}
        self.expanded=(x-214,y-214,x+12214,y+12214)
        self.usage={}
        if landuse._path().exists() or not trial:self.usage=landuse.read(*self.expanded)
        for k,g in self.usage.items():self.layers[k]=sh.STRtree(g)
        from ..monuments.greens import read as spaces
        from ..houses.grounds.beds import CORFE
        hard=[r['geometry']for r in spaces(*self.expanded,kinds=('public_square','pedestrian_area'))if r['geometry'].area>1.]
        if CORFE.intersects(sh.box(*self.expanded)):hard.append(CORFE)
        if hard:self.layers['civic_square']=sh.STRtree(hard)
        self.strips=combine(turf.read(*self.expanded),db)
        for k,g in self.strips.items():
            if k not in (*turf.KEYS,'green','restore'):continue
            if len(g):self.layers['strip_'+k]=sh.STRtree(g)
        if 'strip_airfield' in self.layers:
            g=self.usage.get('airfield',[])
            self.layers['airfield']=sh.STRtree(list(g)+self.strips['airfield'])
        self.farms(db)
        self.paths(db)
        from .walks import Walks
        self.walks=Walks(x,y,trial)
        self.roofs(STAGE if trial else PACK)
    def farms(self,db):
        parts=[]
        for k in (33,50,31,32,34,35,37):
            if k not in db:continue
            g=db[k][0];size=sh.area(g)
            j=np.flatnonzero((size>210)&(size<8e6))
            # User-mapped small fields win over large land-use polygons.
            parts.extend((0 if k==33 and size[i]>400000 else 1 if k==50 else 2,-size[i],k,g[i])for i in j)
        if not parts:
            self.farm=sh.STRtree([]);self.attributes=np.empty((0,5),'f4');return
        parts.sort(key=lambda t:(t[0],t[1]))
        self.farm=sh.STRtree([t[3]for t in parts])
        types=np.array([{33:3,31:1,32:2,34:4,35:1,37:7,50:3}[p[2]]for p in parts])
        keys=np.array([zlib.crc32(g.wkb)for g in self.farm.geometries],dtype='u4')
        types[(types==3)&(keys%100<19)&(np.abs(np.array([p[1]for p in parts]))<520000)]=4
        _,length,width,axis=axes(self.farm.geometries)
        tags=types*32+np.rint(axis*(32./np.pi)).astype('i4')%32
        crop=fields.refine(self.farm,tags)
        angle=(tags%32)*np.pi/32
        # UKFields polygons follow a 10 m interpretation grid. Its
        # orthogonal staircase is a sampling artefact, not a hedge. Use
        # unmodified source geometry for class assignment and seed only.
        approx=np.array([k==50 for _,_,k,_ in parts])
        g=self.farm.geometries.copy()
        if np.any(approx):
            modified=sh.simplify(g[approx],6.85,preserve_topology=False)
            ok=(~sh.is_empty(modified))&(sh.area(modified)>130)
            g[np.flatnonzero(approx)[ok]]=modified[ok]
            self.farm=sh.STRtree(g)
        self.attributes=np.column_stack([np.cos(angle),np.sin(angle),tags>>5,crop,(keys%65521)+65536*approx]).astype('f4')
    def paths(self,db):
        lines=[];kinds=[];widths=[];soft=[];hard=[]
        for k in (76,28,29,20,74,26,25,27,15,13,14,12,10,11,9,8,7,6,5,4,19,3,18,2,17,1,75,16,21,22,42,43):
            if k not in db:continue
            g,idx,flag,w=db[k]
            # Do not project a bridge onto a river below or a tunnel onto a hill.
            sel=(flag&6)==0
            if k in (21,22,42,43):
                if k<=22:
                    if k==22:
                        # Site-specific axes with material evidence are
                        # rasterised below at their supported width.
                        specific=self.strips['register']
                        for j,v in enumerate(idx):
                            r=specific.get('w'+str(v))
                            if r and r['kind'] and r['geometry'] is not None:sel[j]=False
                    nominal=np.where((flag&64)>0,18,12 if k==22 else 5.2)
                    rad=.5*np.where((w>2)&(w<145),w,nominal)
                    # Buffer only the small number of runway centrelines.
                    g=sh.buffer(g,rad,cap_style='flat',quad_segs=2)
                soft.extend(g[sel&((flag&64)!=0)])
                hard.extend(g[sel&((flag&64)==0)])
                continue
            if k<20:
                kind=LANE[k];nominal=ROADS[k]
            else:
                kind,nominal={20:(8,2.4),25:(9,4.1),26:(10,1.6),27:(11,2.1),28:(12,.76),29:(13,.41),
                              74:(10,1.2),75:(7,2.7),76:(14,3.2)}[k]
            ww=w[sel]*(2 if k==76 else 1)
            widths.extend(np.where((ww>.34)&(ww<120),np.clip(ww,.46*nominal,2.25*nominal),nominal))
            lines.extend(g[sel]);kinds.extend([kind]*int(sel.sum()))
        # Keep service drive surfacing when it was explicitly tagged.
        # These rectangles share their axes with the close view.
        from ..houses.grounds import read as details
        drives=details(*self.expanded).get('driveway')
        if drives is not None and len(drives):
            pos=drives[:,:2]
            theta=np.deg2rad(drives[:,2])
            step=.5*drives[:,3,None]*np.column_stack([np.cos(theta),np.sin(theta)])
            edges=sh.linestrings(np.stack([pos-step,pos+step],axis=1))
            self.drive=sh.STRtree(edges)
            self.types=drives[:,5].astype('u1')+15
            self.gauge=drives[:,4].clip(1.8,5.5)
        else:self.drive=None
        self.lines=sh.STRtree(lines);self.kind=np.array(kinds,'u1');self.width=np.array(widths,'f4')
        if soft:self.layers['mown']=sh.STRtree(soft)
        if hard:self.layers['runway']=sh.STRtree(hard)
    def roofs(self,root):
        # Fixed 20-byte record. Do the initial selection in array space
        # before constructing any shape objects around the block boundary.
        from ..houses.pack import header
        dtype=np.dtype([('x','u2'),('y','u2'),('a','i2'),('l','u2'),('w','u2'),('use','u1'),('fit','u1'),
               ('plate','u1'),('rise','u1'),('wall','u1'),('roof','u1'),('form','u1'),('family','u2'),('kind','u1')])
        info=[];rects=[]
        for a,b in panes(self.x,self.y):
            path=root/'Houses'/(name(a,b)+'.roof')
            if not path.exists():continue
            with path.open('rb')as f:sig,u,v,*sizes=header.unpack(f.read(header.size))
            assert sig==b'OSHOME01' and (a,b)==(u,v)
            q=np.fromfile(path,dtype,offset=header.size)
            page=np.repeat(np.arange(400),np.asarray(sizes)//20)
            x=a+page%20*600+.01*q['x'];y=b+page//20*600+.01*q['y']
            l,t,r,h=self.expanded;sel=(x>l)&(x<r)&(y>t)&(y<h)
            q=q[sel];x=x[sel];y=y[sel]
            if len(q)==0:continue
            path=path.with_suffix('.tint')
            if not path.is_file() and root==PACK:raise FileNotFoundError(path)
            tint=painter(path,np.asarray(sizes)//20,a,b)[sel]
            angle=q['a']*.0001;c=np.cos(angle);s=np.sin(angle)
            rects.append(vertices(x,y,c,s,q['l']*.01,q['w']*.01))
            info.append(np.column_stack([x-self.x,y-self.y,c,s,q['l']*.01,q['w']*.01,q['use'],q['plate']*.1,q['rise']*.1,q['roof'],q['family'],q['kind'],q['fit'],((q['form']&7)*8)|((q['form']>>3)&7)|(q['form']&192),tint]))
        if intersects(self.expanded,(502000,108000,526000,117000)):
            path=root/'Houses'/'Downs.bin'
            survey=path.with_suffix('.tint')
            if not survey.is_file() and root==PACK:raise FileNotFoundError(survey)
            data=reference_buildings(path,path.stat().st_mtime_ns,survey.stat().st_mtime_ns if survey.exists() else 0)
            w0,s0,e1,n1=self.expanded
            a,b=data[:,0],data[:,1]
            part=data[(a>w0)&(a<e1)&(b>s0)&(b<n1)]
            if len(part):
                x,y,angle,l,w=part[:,:5].T;c=np.cos(angle);s=np.sin(angle)
                rects.append(vertices(x,y,c,s,l,w))
                info.append(np.column_stack([x-self.x,y-self.y,c,s,part[:,3:]]))
        from .profiles import Skyline
        self.skyline=Skyline(root,self.x,self.y)
        stacked=np.vstack(info)if info else np.empty((0,17))
        keep=self.skyline.keep(stacked)
        self.housing=sh.STRtree(np.concatenate(rects)[keep]if rects else [])
        self.plans=np.zeros((len(self.housing),23),'f4')
        if info:self.plans[:,:17]=stacked[keep]
    def cell(self,x,y,m):return Stamp(self,x,y,m)
class Stamp:
    def __init__(self,parent,x,y,m):
        self.parent=parent;self.step=m
        self.region=sh.box(x-12,y-12,x+3156,y+3156)
        self.w=x;self.s=y;self.n=3144//m
        assert self.n*m==3144
        self.origin=np.array([x+m*.5,y+m*.5])
    def blank(self,t='u1'):return np.zeros((self.n,self.n),t)
    def coord(self,xy):return np.rint((xy-self.origin)*(16./self.step)).clip(-2.1e9,2.1e9).astype('i4')
    def fill(self,plane,g,ids):
        if len(g)==0:return
        # One fill call per polygon keeps overlaps solid. Interior rings
        # use the odd-even rule within that polygon only.
        polys,rev=sh.get_parts(g,return_index=True)
        rings,local=sh.get_rings(polys,return_index=True)
        if not len(rings):return
        sizes=sh.get_num_coordinates(rings)
        a=self.coord(sh.get_coordinates(rings))
        pieces=np.split(a,np.cumsum(sizes)[:-1])
        if len(rings)==len(polys):
            for p,k in zip(pieces,ids[rev]):cv2.fillPoly(plane,[p],int(k),shift=4)
        else:
            loc=np.r_[np.flatnonzero(np.diff(local))+1,len(rings)]
            i=0
            for j,k in zip(loc,ids[rev]):cv2.fillPoly(plane,pieces[i:j],int(k),shift=4);i=j
    def land(self,style):
        out=self.blank()
        for value,keys in style:
            for k in keys:
                tree=self.parent.layers.get(k)
                if tree is None:continue
                i=tree.query(self.region)
                if len(i):self.fill(out,tree.geometries[i],np.full(len(i),value,'u1'))
        return out
    def listed(self,tree,attr):
        out=self.blank('u2');idx=np.sort(tree.query(self.region))
        assert len(idx)<65535
        if len(idx):self.fill(out,tree.geometries[idx],np.arange(1,len(idx)+1,dtype='u2'))
        return out,np.ascontiguousarray(attr[idx])
    def boundaries(self,fields,attrs):
        # Infer cultivation direction from 10 m parcels. Set the physical
        # headland from a separate drawing of the surveyed vector edges.
        # Drawing over the coarse pixels on one side alone leaves a one
        # pixel staircase where a smaller field overlaps a broad holding.
        if not len(attrs):return fields
        keep=attrs[:,4]<65536
        if keep.all():return fields
        detailed=self.blank('u2')
        if np.any(keep):
            tree=self.parent.farm
            ids=np.sort(tree.query(self.region))
            self.fill(detailed,tree.geometries[ids[keep]],np.flatnonzero(keep)+1)
            detailed[fields==0]=0
        return detailed
    def road(self):
        parent=self.parent;ids=np.sort(parent.lines.query(self.region))
        out=self.blank()
        if parent.drive is not None:
            j=np.sort(parent.drive.query(self.region))
            if len(j):
                coords=self.coord(sh.get_coordinates(parent.drive.geometries[j])).reshape(-1,2,2)
                widths=np.rint(parent.gauge[j]/self.step-.91).clip(1,7).astype(int)
                for p,k,d in zip(coords,parent.types[j],widths):cv2.polylines(out,[p],False,int(k),int(d),shift=4)
        if not len(ids):return out
        lines,rev=sh.get_parts(parent.lines.geometries[ids],return_index=True)
        take=ids[rev]
        a=self.coord(sh.get_coordinates(lines))
        paths=np.split(a,np.cumsum(sh.get_num_coordinates(lines))[:-1])
        # polylines in OpenCV round even and odd widths to the same core.
        # Small ways are tapered in the palette to avoid bright 3 m paths.
        width=np.rint(parent.width[take]/self.step-.91).clip(1,88).astype(int)
        for p,k,d in zip(paths,parent.kind[take],width):
            cv2.polylines(out,[p],False,int(k),int(d),shift=4)
        return out
    def runways(self):
        out=self.land(TURF)
        for r in self.parent.strips['strips']:
            g=r['geometry']
            if not g or r['kind']!='grass' or not self.region.intersects(g):continue
            a,b=r['axis'].coords[0],r['axis'].coords[-1]
            heading=int(round(128*math.atan2(b[1]-a[1],b[0]-a[0])/math.pi))%128
            self.fill(out,[g],np.array([16+heading]))
        return out
    def gardens(self,b):
        # Align the inferred plot strips to the very same houses that
        # are painted at height. No extra photos, addresses or lot IDs.
        out=self.blank('u2')
        if not len(b):return out
        x,y,c,s,l,w,use=b[:,:7].T
        mask=(l>3.45)&(l<31)&(w>3.1)&(w<16.3)&((use==0)|(use==7))
        group=np.flatnonzero(mask)
        if not len(group):return out
        p=np.column_stack([x[group]+self.parent.x-self.w,y[group]+self.parent.y-self.s])
        u=np.column_stack([c[group],s[group]])
        v=np.column_stack([-s[group],c[group]])
        # Small shapes win over wider neighbours at a corner property.
        order=np.argsort(-l[group]*w[group],kind='stable')
        for flank,depth in [(2.2,12.5),(.36,8.5)]:
            U=u*(l[group,None]*.5+flank)
            V=v*(w[group,None]*.5+depth)
            z=np.stack([p-U-V,p+U-V,p+U+V,p-U+V],axis=1)
            z=np.rint((z-.5*self.step)*(16./self.step)).astype('i4')
            for poly,key in zip(z[order],group[order]+1):
                cv2.fillConvexPoly(out,poly,int(key),shift=4)
        return out
    def layers(self):
        f,a=self.listed(self.parent.farm,self.parent.attributes)
        h,b=self.listed(self.parent.housing,self.parent.plans)
        use=self.land(GROUND);lots=self.gardens(b)
        if (use==3).any():
            homes=cv2.dilate((lots>0).astype('u1'),np.ones((3,3),'u1'),iterations=max(1,round(13/self.step)))
            f[(use==3)&(homes>0)]=0
        # Cultivation records may pre-date new paved ground and public greens.
        clear=np.zeros(256,'u1')
        clear[[4,5,6,7,8,9,19,23,24,25,26]]=1
        f[clear[use]!=0]=0
        return use,self.runways(),self.road(),f,a,h,b,lots
