"""Register mapped wall/roof colours and rooftop solar in survey coordinates.

All source object associations stay in the private processing database.
Colour names denote construction materials, not saturated computer colours.
The estimates below are RGB before the simulator's illumination and texture.
"""
from concurrent.futures import ProcessPoolExecutor,as_completed
from collections import Counter,defaultdict
import argparse,hashlib,math,time,struct,zlib,json
from pathlib import Path
import shapely as sh
import numpy as np
from . import annotations,observed as fmt,shopfit,workunits
from .pack import header,ROOT,DEST,cache,write
from .masses import ANNEX
from .holiday import fit as holidayfit
from ..terrain import stamp

# Common mapped terms including CSS 'darkgrey', which has a higher
# nominal brightness than 'grey'. Keep the intended ordering on roofs.
tones={
'white':((222,220,211),(168,169,165)), 'ivory':((221,214,192),(160,154,141)),
'grey':((147,146,140),(97,98,99)), 'lightgrey':((184,184,179),(124,125,123)),
'darkgrey':((96,96,94),(76,78,80)), 'silver':((168,169,167),(138,140,136)),
'black':((60,59,56),(62,64,67)), 'brown':((130,94,76),(96,77,66)),
'darkbrown':((93,71,60),(77,66,61)), 'lightbrown':((171,130,98),(124,94,75)),
'red':((152,88,70),(137,79,60)), 'darkred':((121,72,60),(111,66,56)),
'maroon':((114,66,55),(105,66,59)), 'orange':((183,114,75),(149,87,61)),
'terracotta':((170,98,72),(147,84,62)), 'beige':((207,191,158),(149,131,104)),
'tan':((178,150,119),(136,112,91)), 'yellow':((220,188,117),(173,139,79)),
'cream':((218,208,179),(156,145,119)), 'pink':((210,160,151),(156,104,94)),
'blue':((120,149,165),(73,97,119)), 'green':((131,149,112),(82,104,91)),
'lightyellow':((223,212,166),(166,150,108)), 'lightblue':((164,188,196),(116,139,147)),
'brick':((149,98,76),(121,83,63)), 'slate':((102,105,106),(78,82,87)),
}

def surface(item,roof=False):
    if not item or item.get('status')!='single':return None
    options=item.get('options',[])
    if len(options)!=1:return None
    atom=options[0]
    label=atom.get('label','').replace('gray','grey').replace('_','').replace(' ','')
    if label in tones:return tones[label][int(roof)]
    if 'rgb' not in atom:return None
    r,g,b=atom['rgb']
    y=.28*r+.59*g+.13*b
    # Tone down diagrammatic primary colours without flattening a subtle
    # measured difference in a hex value. Pale roofs receive more dirt.
    bright=(54+.51*y) if roof else (48+.69*y)
    factor=min(.62 if roof else .79,(63 if roof else 81)/max(1,max(r,g,b)-min(r,g,b)))
    return tuple(int(min(229,max(33,round(bright+(c-y)*factor)))) for c in (r,g,b))

plans_dtype=np.dtype('u2,u2,i2,u2,u2,u1,u1,u1,u1,u1,u1,u1,u2,u1')
reference_dtype=np.dtype('u4,f4,f4,f4,f4,f4,u1,u1,u1,u1,u1,u1,u2,u1,u1,u1')
assert plans_dtype.itemsize==20 and reference_dtype.itemsize==35
def plans(raw,downs):
    if downs:
        magic,_,n=struct.unpack_from('<8sII',raw)
        assert magic==b'OSRIDG02' and n<50001
        a=np.frombuffer(raw,reference_dtype,offset=16)
        assert len(a)==n
        return (502000,108000,526000,117000),[n]+[0]*399,np.column_stack([
            a['f1'].astype('f8')+502000,a['f2'].astype('f8')+108000,
            a['f3'],a['f4'],a['f5'],a['f14'],a['f6'],a['f10']])
    tag,x,y,*lengths=header.unpack_from(raw)
    assert tag==b'OSHOME01' and len(raw)==header.size+sum(lengths)
    sizes=np.asarray(lengths)//20
    a=np.frombuffer(raw,plans_dtype,offset=header.size)
    pg=np.repeat(np.arange(400),sizes)
    return (x,y,x+12000,y+12000),sizes,np.column_stack([x+600*(pg%20)+a['f0']*.01,
         y+600*(pg//20)+a['f1']*.01,a['f2']*.0001,a['f3']*.01,a['f4']*.01,a['f5'],a['f6'],a['f10']])

def rectangles(a):
    x,y,r,l,w=a[:,:5].T
    c=np.cos(r)[:,None];s=np.sin(r)[:,None]
    u=l[:,None]*[[-.5,.5,.5,-.5]];v=w[:,None]*[[-.5,-.5,.5,.5]]
    return sh.polygons(np.dstack((x[:,None]+u*c-v*s,y[:,None]+u*s+v*c)))

def matches(rows,a,stat):
    # No marker can be transferred to an annex, outbuilding or landmark.
    active=np.flatnonzero(np.isin(a[:,5],[0,7])&((a[:,6].astype('u1')&ANNEX)==0)&
                            (a[:,3]>=2.85)&(a[:,4]>=2.7))
    if not len(active) or not rows:return {}
    g=rectangles(a[active])
    tree=sh.STRtree(g)
    obs=np.array([r['geometry']for r in rows],dtype=object)
    # Start with the actual mapped footprint. A point close to two gables
    # is less useful than a point unambiguously inside one roof.
    i,j=tree.query(obs,predicate='intersects')
    if not len(i):return {}
    role=np.array([r['role'] for r in rows])
    ar=sh.area(obs); size=sh.area(g)
    planar=ar[i]>.01
    inside=np.zeros(len(i))
    inside[planar]=sh.area(sh.intersection(obs[i[planar]],g[j[planar]]))
    ca=inside/np.maximum(ar[i],.01); cb=inside/size[j]
    array=role[i]=='array_outline'
    point=(role[i]=='array_marker')&~planar
    common=(role[i]=='building')|(role[i]=='building_part')|(role[i]=='roof_presence')
    accepted=(common&planar&(cb>=.635)&(ca>=.235))|(array&(ca>=.79)&(cb<=.81))|point
    # Markers and outlines go to one rendered roof only. Also check
    # distance to each edge to avoid attaching a panel on a contact line.
    hits=np.bincount(i[accepted],minlength=len(rows))
    links=defaultdict(dict)
    for ix in np.flatnonzero(accepted):
        k=int(i[ix]);slot=int(active[j[ix]]);row=rows[k];part=links[slot]
        quality=(1 if row['scope']=='home' else 0)|(2 if row['evidence']=='roof_geometry_match' else 0)
        rank=float(.72*cb[ix]+.28*ca[ix])+.015*(quality&1)
        if row['feature_type']=='colour':
            for key in ('wall','roof'):
                item=row['annotations']['colours'].get(key)
                tint=surface(item,key=='roof')
                if tint is None:continue
                # For two similar conflicting footprint matches keep the
                # original palette. A wall does not determine a roof.
                code=quality
                if item['options'][0]['format']in ('hex','rgb'):code|=4 if key=='wall' else 8
                part.setdefault(key,[]).append((rank,tint,code))
            continue
        if hits[k]!=1 or a[slot,7]==3:continue
        e,n,r,l,w=a[slot,:5]
        dx=row['easting']-e;dy=row['northing']-n
        u=math.cos(r)*dx+math.sin(r)*dy;v=math.cos(r)*dy-math.sin(r)*dx
        if point[ix] and min(.5*l-abs(u),.5*w-abs(v))<.36:continue
        flags=fmt.SOLAR
        length=width=bearing=0
        if common[ix]:
            u=v=0.;flags|=fmt.PRESENCE
        elif array[ix] and row.get('length_m') and row.get('width_m') and row.get('axis_deg') is not None:
            L=row['length_m'];W=row['width_m'];A=ar[k]
            if 1.4<=L<=21 and .64<=W<=9 and A>=L*W*.73:
                flags|=fmt.OUTLINE
                length=round(10*L);width=round(10*W);bearing=round(row['axis_deg'])%180
        if max(abs(u),abs(v))>12.7 or abs(u)>.5*l or abs(v)>.5*w:continue
        rank=3 if flags&fmt.OUTLINE else 1 if flags&fmt.PRESENCE else 2
        rank+=min(ar[k]/1000,.6)-.012*bool(quality&2)
        part.setdefault('solar',[]).append((rank,(flags,round(10*u),round(10*v),length,width,bearing),quality))
    answer={}
    for slot,options in links.items():
        flags=quality=0;channels=[]
        for key,flag in [('wall',fmt.WALL),('roof',fmt.ROOF)]:
            matches=sorted(options.get(key,[]),reverse=True)
            if matches and not any(matches[0][0]-v[0]<.093 and matches[0][1]!=v[1] for v in matches[1:]):
                _,rgb,q=matches[0];channels.extend(rgb)
                flags|=flag;quality|=q;stat[key]+=1
            else:
                if matches:stat['conflict']+=1
                channels.extend((0,0,0))
        u=v=l=w=t=0
        if 'solar'in options:
            _,(code,u,v,l,w,t),q=max(options['solar'])
            flags|=code;quality|=q
            stat['outline'if code&fmt.OUTLINE else 'presence'if code&fmt.PRESENCE else 'marker']+=1
            if q&2:stat['geometric']+=1
            stat['extra_arrays']+=len(options['solar'])-1
        if flags:answer[slot]=(flags,quality,*channels,u,v,l,w,t,0)
    return answer

def bake(path):
    raw=path.read_bytes()
    (x,y,r,t),sizes,a=plans(raw,path.name=='Downs.bin')
    stat=Counter()
    rows=annotations.read(x-28,y-28,r+28,t+28) if len(a)else []
    notes=matches(rows,a,stat)
    shopfit.attach((x,y,r,t),a,notes,stat,rectangles,surface)
    if path.name!='Downs.bin':
        kind=np.frombuffer(raw,plans_dtype,offset=header.size)['f13']
        workunits.attach(x,y,a,kind,notes,stat,rectangles)
        raw_plans=np.frombuffer(raw,plans_dtype,offset=header.size)
        storeys=(raw_plans['f10']>>3)&7
        heights=(raw_plans['f7'].astype('f4')+raw_plans['f8'])*.1
        holidayfit.attach((x,y,r,t),a,storeys,heights,notes,stat,rectangles)
    base=fmt.offsets(sizes)
    data=bytearray();groups=[0]*400
    for slot,note in sorted(notes.items()):
        page=int(np.searchsorted(base,slot,side='right')-1)
        assert 0<=page<400 and 0<=slot-base[page]<sizes[page]
        data.extend(fmt.record.pack(slot-base[page],*note))
        groups[page]+=1
    dest=path.with_suffix('.tint')
    write(dest,fmt.header.pack(fmt.magic,x,y,len(a),zlib.crc32(raw),*groups)+data)
    idx,q=fmt.read(dest,sizes,x,y,raw)
    assert idx.tolist()==sorted(notes)
    stat.update(dict(plans=len(a),observed=len(idx),bytes=len(data)+fmt.header.size))
    return stat

def verify(path):
    raw=path.read_bytes()
    (x,y,r,t),sizes,a=plans(raw,path.name=='Downs.bin')
    dest=path.with_suffix('.tint')
    idx,q=fmt.read(dest,sizes,x,y,raw)
    g=a[idx];f=q['flags']
    work=f==fmt.UNITS
    assert np.isin(g[work,5],[1,3]).all(),path
    lodges=f==fmt.LODGE
    assert np.isin(g[lodges,5],[0,5,6]).all() and not np.any(g[lodges,6].astype(int)&(4|2|64|128)),path
    assert np.isin(g[~work&~lodges,5],[0,3,7]).all() and not np.any(g[:,6].astype('u1')&ANNEX),path
    assert not np.any((g[:,5]==3)&~work&(((f&fmt.SHOP)==0)|((f&fmt.SOLAR)>0))),path
    front=q['street']>>5
    assert not np.any(((front==3)&((g[:,6].astype(int)&64)!=0))|((front==4)&((g[:,6].astype(int)&128)!=0))),path
    assert np.all((g[:,7]!=3)|((f&4)==0)),path
    assert np.all(abs(q['a'])<=5*g[:,3]+.5) and np.all(abs(q['b'])<=5*g[:,4]+.5),path
    return Counter(plans=len(a),observed=len(idx),bytes=dest.stat().st_size,
               wall=int(sum((f&1)!=0)),roof=int(sum((f&2)!=0)),outline=int(sum((f&8)!=0)),
               marker=int(sum((f&28)==4)),presence=int(sum((f&16)!=0)),
               lodges=int(lodges.sum()),workshop=int(work.sum()),service_sections=sum((int(u)+256*int(v)).bit_count()for u,v in zip(q['length'][work],q['span'][work])),
               streetfronts=int(sum((f&fmt.SHOP)>0)),street_doors=int(sum(front>0)))

def main():
    args=argparse.ArgumentParser()
    args.add_argument('--trial',action='store_true')
    args.add_argument('--verify',action='store_true')
    args.add_argument('--jobs',type=int,default=3)
    args.add_argument('--only',nargs='+')
    a=args.parse_args()
    root=ROOT/'stage/Houses' if a.trial else DEST
    todo=[root/'Downs.bin',*sorted(root.glob('*.roof'))]
    if a.only:todo=[p for p in todo if p.stem in a.only]
    if not a.trial and not a.only:assert len(todo)==1969
    audit=cache/'annotations'/root.parent.name
    audit.mkdir(exist_ok=True,parents=True)
    start=time.monotonic();total=Counter();stats={}
    with ProcessPoolExecutor(a.jobs) as pool:
        tasks={pool.submit(verify if a.verify else bake,p):p for p in todo}
        for i,f in enumerate(as_completed(tasks),1):
            value=f.result()
            total.update(value);p=tasks[f];stats[p.stem]=dict(value)
            if i%50==0 or i==len(todo):stamp('validated'if a.verify else 'matched',i,len(todo),dict(total),round(time.monotonic()-start,1))
    if not a.only:
        sources=[Path(__file__),Path(fmt.__file__),Path(shopfit.__file__),Path(workunits.__file__),Path(holidayfit.__file__)]
        write(audit/('check.json' if a.verify else 'matches.json'),json.dumps(dict(
            code=hashlib.sha256(b''.join(p.read_bytes() for p in sources)).hexdigest(),
            holiday=(cache/'holiday/holiday.sqlite3').stat().st_mtime_ns,source=annotations.db_path().stat().st_mtime_ns,shops=(cache/'shopindex'/shopfit.shopindex.FILENAME).stat().st_mtime_ns,total=total,blocks=stats),sort_keys=True).encode())
if __name__=='__main__':main()

