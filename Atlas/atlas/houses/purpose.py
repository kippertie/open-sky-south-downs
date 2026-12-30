"""Distinguish multiple premises from multiple houses on untyped outlines.

Land use does not overrule an identified house, a shared party wall or a
known cottage/terrace. In particular a yard may include the owner's home.
Require a matched envelope, and inspect the height field for ambiguous
farm buildings. The code returned selects an existing built form, never
adds an address or writes an inferred use back to the source index.
"""
import numpy as np
import shapely as sh
from .. import landuse

def context(db,p,l,r):
    """Test the middle and both ends. A polygon touching only a corner of
    one building cannot convert a whole street. Disallow housing overlaps.
    """
    axis=np.column_stack((np.cos(r),np.sin(r)))
    samples=p[:,None,:]+(axis*l[:,None])[:,None,:]*np.array([-.345,-.172,0,.172,.345])[None,:,None]
    probe=sh.points(samples.reshape(-1,2))
    use=np.zeros(len(p),'u1')
    for code,labels in ((16,('commercial','retail')),(11,('farmyard',)),
                        (15,('industrial','storage','port','airfield')),
                        (255,('residential',))):
        candidates=[db[k]for k in labels if k in db and len(db[k])]
        if not candidates:continue
        i,_=sh.STRtree(np.concatenate(candidates)).query(probe,predicate='intersects')
        inside=np.zeros(len(probe),bool);inside[i]=True
        n=inside.reshape(-1,5).sum(1)
        use[n>=(2 if code==255 else 4)]=code
        if code==255:use[(n>0)&(n<2)&(use==0)]=255
    return use

def levels(surface,p,l,w,r):
    """Lower roof and typical ridge along the length. Never treat missing
    returns, trees or an open court as a low-pitched industrial roof."""
    x,y=p.T
    c=np.cos(r)[:,None,None];s=np.sin(r)[:,None,None]
    u=l[:,None,None]*np.linspace(-.426,.426,13)[None,None,:]
    v=w[:,None,None]*np.linspace(-.369,.369,7)[None,:,None]
    a=((x-surface.x)[:,None,None]+u*c-v*s).astype('i4').clip(0,surface.side-1)
    b=((y-surface.y)[:,None,None]+u*s+v*c).astype('i4').clip(0,surface.side-1)
    z=surface.sparse[b//5,a//5]
    if surface.grid is not None:
        finer=surface.grid[b,a]
        strong=(finer>0).mean((1,2))>=.8
        z[strong]=finer[strong]
    else:strong=np.zeros(len(l),bool)
    # Coarse fallback only on wide blocks. Require full interior support.
    z[~strong&((l<28)|(w<12.5))]=0
    # Require an actual roof across most samples before using this cue.
    flat=z.reshape(len(l),-1)
    q=(np.sort(flat,axis=1)[:,[20,47,80]].astype(float)-1)*.2
    q[((flat>=11).mean(1)<.78)|((flat>0).mean(1)<.964)]=0.
    return q.T

def choose(use,n,l,w,area,lo,mid,hi,storeys):
    """Return farm (11), works (15), commercial (16), apartments (8)
    or zero to keep the existing evidence-driven domestic fit."""
    fill=area/max(l*w,1.)
    block=fill>=.762
    deep=l>=24 and w>=11.15 and area>=285
    hall=area>=595 and w>=14.5 and l>=31
    low=2.36<=mid<=5.05 and hi<6.33 and hi-lo<2.38 and storeys<=1
    tall=mid>=9.22 or storeys>=3
    if use==255:return 0
    if use==15:
        if tall and n>=6 and storeys>=3:return 16
        if (not n and area>=156 and w>=6.4 or deep or hall or
            block and l>=23 and area>=214 and (w>=10.56 or low) or
            area>=460 and w>=11.7 and l>=21.3):
            return 15
    if use==11:
        # Exclude likely two-storey farmhouses and converted cottages.
        if tall:return 0
        if not n and w>=5.47 and area>=133 and (low or l>=18.2 or area>=242):return 11
        if storeys>=2 or mid>=6.4 and (w<13 or area<595):return 0
        if hall or area>=490 and l>=32 and w>=11.15:return 11
        if low and (deep or l>28 and area>=205 and block or area>=340 and l>=25):return 11
    if use==16:
        # Commercial districts contain homes above the high street.
        if hall or (deep and (w>=12.45 or low) and area>=349) or block and l>=45 and w>=11.4:return 16
    if use==0 and n>=3:
        # An unlabelled regular slab needs more than just its dimensions.
        if fill>.932 and w>=14.2 and l>=46 and area>=740 and low and hi-lo<1.55:return 15
        if w>=15.3 and l>=46 and area>=990 and n>=9 and tall and lo>6.95:return 8
    return 0

def upper_floors(surface,p,storeys):
    # A courtyard can fall almost entirely outside its own L-shaped
    # roof. Look over the recorded premises, not the courtyard centre.
    if storeys>=4:return True
    xy=np.asarray(p)
    z,fine=surface.above(xy[:,0],xy[:,1])
    above=(z>=50).sum()
    return above>=.7*len(p) and (np.median(z)>=55 or storeys==3)

def structural_plate(code,category,area,l,w,n,levels,shape,lo,mid,hi,mapped,joined):
    """Keep one floor plate over several premises when the roof is
    demonstrably non-domestic in scale. A shared edge alone cannot turn
    adjoining houses into an industrial range, or the reverse.
    """
    if category not in (0,1,2) or area<310 or w<10.8 or l<19:return 0
    # A large block can have rows of flats over a high street. The
    # floor plate also needs high returns over most of its interior.
    if n>=2 and l>=21 and w>=11.65 and area>=348 and levels not in (1,2,3):
        flat=shape in (0,1) and mid>=14.15 and lo>=11.87 and hi-lo<=2.02
        tall=(mid>=16.15 and (lo>=10.45 or (area>=815 and lo>=4.66 and hi>=19.5)))
        multi=(levels>=5 and mid>=11.05 or mapped>=80 and mid>=13.0)
        if (flat or tall or multi) and (lo>6.5 or n>=5) and (
            n>=6 or w>=14 or levels>=5 or mapped>=80):
            return 16 if code==16 and category<2 else 8
    if not joined or category>1:return 0
    # Individual business units can share a fire wall. This exception
    # only applies to a deep contiguous range on industrial ground,
    # with a low-variance top over the long sides and limited height.
    if code!=15 or levels>2 or shape not in (0,1,4) or n>max(7,area/68):return 0
    full=area/(l*w)
    if (full>=.858 and l>=20.1 and w>=11.75 and area>=293 and
        3.11<=lo<=mid<=10.82 and hi-lo<=2.54 and hi-mid<.87 and
        (hi-lo<1.39 or w>=14.86 and area>=660)):
        return 15
    return 0

def classify(x,y,meta,centres,l,w,r,a,points,links,surface,count,geom=None):
    from . import estates
    potential=(a>=835)&(w>=14.1)&(l>=30.)
    possible=((meta[:,0]<=1)|((meta[:,0]==2)&potential))&(l>=12.)&(w>=5.47)&(a>=133.)
    broad=(a>=310)&(w>=10.8)&(l>=19.)&(meta[:,0]<=2)
    possible|=broad
    joined=np.zeros(len(a),bool)
    if links:
        joined[list(links)]=True
        possible[joined&~broad]=False
    i=np.flatnonzero(possible)
    if not len(i):return {}
    db=landuse.read(x-320,y-320,x+12320,y+12320)
    use=context(db,centres[i],l[i],r[i])
    if geom is None:
        direct=np.zeros(len(i),'u1');campus=near=np.zeros(len(i),bool)
    else:direct,campus,near=estates.context(x,y,geom[i])
    keep=((use>0)&(use<255))|((use==0)&(a[i]>=610)&(w[i]>=12.2)&(l[i]>=40))|potential[i]|(direct>0)|campus|near|broad[i]
    i=i[keep];use=use[keep]
    direct=direct[keep];campus=campus[keep];near=near[keep]
    if not len(i):return {}
    lo,mid,hi=levels(surface,centres[i],l[i],w[i],r[i])
    picked={}
    for j,t in enumerate(i):
        n=len(points.get(t,()))
        shape=structural_plate(use[j],meta[t,0],a[t],l[t],w[t],n,meta[t,1],meta[t,4],
                               lo[j],mid[j],hi[j],meta[t,2],joined[t])
        if shape:
            role=shape
            count['linked_factory'if shape==15 else 'upper_slab']+=1
        elif joined[t]:continue
        elif meta[t,0]<=1 and direct[j]:
            count['function_match']+=1
            role=int(direct[j])
        elif (use[j] in (0,16,255) and potential[t] and n>=14 and n>=a[t]/99
            and upper_floors(surface,points[t],meta[t,1])):
            role=8 if use[j]!=16 else 16
        elif meta[t,0]==2:continue
        else:
            role=choose(use[j],n,l[t],w[t],a[t],lo[j],mid[j],hi[j],meta[t,1])
            if not role:
                role=estates.broad(use[j],n,l[t],w[t],a[t],lo[j],mid[j],hi[j],meta[t,1],campus[j],near[j])
                if role:count['campus_site' if role==17 else 'continuous_slab']+=1
        if not role:continue
        picked[t]=role
        count[{11:'farm_group',15:'works_group',16:'business_group',17:'public_group',8:'tall_group'}[role]]+=1
        if n>=3:count['multi_occupier']+=1
    return picked
