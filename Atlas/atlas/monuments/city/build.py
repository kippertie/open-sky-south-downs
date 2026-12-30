"""Build authored urban landmarks and city/port silhouettes into Index.bin.

The source shapes are mapped BNG footprints and stadium stand members. Heights
prefer mapped part data and paired local observations, with explicit fallback
dimensions for recognizable skyline landmarks. No imagery or textures are used.
"""
from __future__ import annotations
import json, math, os, sys
from pathlib import Path
import numpy as np

ATLAS = Path(__file__).resolve().parents[2]
os.environ.setdefault("XC_CACHE", str(ATLAS.parent / "cache"))
from ..model import (Model, FAR, LOCAL, CLOSE, ROOF, TREE, ALL, BRICK, FLINT,
    RENDER, ZINC, TAR, PANES, SLATE, RENDER, tone, z, between, lens, frame,
    footprint, polygons, rgb8, SRC)
from ..members import beam, circle, band
from ...towns.catalogue import connect, get, descendants, connect_surveys, observation

DBPATH = SRC / "towns" / "towns.sqlite3"
SURVEYPATH = SRC / "towns" / "heights.sqlite3"
OUT = SRC / "monuments" / "city"

# Curated source landmarks. `style` selects the authored form family and
# fallback is a model top in metres above local ground, not a survey claim.
ROOTS = {
    "r11106560": ("Spinnaker Tower", "spinnaker", 170),
    "w32394291": ("Portsmouth Guildhall", "civic", 31),
    "r3369797": ("Southampton Civic Centre", "civic", 37),
    "w508688901": ("Southampton Harbour Hotel", "highrise", 55),
    "w22751075": ("Cabot Tower", "tower", 32),
    "w4309554": ("Bristol City Hall", "civic", 32),
    "w94826517": ("Bristol Beacon", "civic", 28),
    "w1287329038": ("Principality Stadium", "stadium", 74),
    "w68424396": ("Cardiff City Stadium", "stadium", 35),
    "r11222910": ("Cardiff City Hall", "civic", 37),
    "w987017194": ("Wales Millennium Centre", "millennium", 36),
    "w96173955": ("Reading Town Hall", "civic", 28),
    "w31110737": ("The Shard", "highrise", 310),
    "w5986754": ("One Canada Square", "highrise", 235),
    "w4959489": ("30 St Mary Axe", "gherkin", 180),
    "w5022282": ("BT Tower, London", "bt", 188),
    "w4965216": ("Battersea Power Station", "powerhouse", 101),
    "w486297861": ("London Stadium", "stadium", 52),
    "w1169737833": ("London Aquatics Centre", "aquatics", 30),
    "w29461262": ("Beetham Tower", "highrise", 169),
    "w99403577": ("Old Trafford", "stadium", 52),
    "w26329734": ("Etihad Stadium", "stadium", 50),
    "w23112318": ("Manchester Central Convention Complex", "civic", 34),
    "r5409378": ("Manchester Town Hall", "civic", 39),
}

PALETTE = {
    "glass": (100, 139, 153), "blueglass": (77, 124, 151),
    "stone": (188, 179, 158), "lightstone": (204, 196, 177),
    "brick": (147, 79, 59), "redbrick": (160, 75, 52),
    "steel": (109, 119, 124), "white": (205, 208, 201),
    "dark": (77, 85, 89), "green": (58, 106, 75),
}

def material(f):
    t=f.tags
    if t.get("building:material")=="brick" or t.get("building:colour") in ("red","#b55a45"): return "brick"
    if t.get("building:material")=="stone": return "stone"
    if t.get("building:material")=="glass" or f.kind=="highrise": return "glass"
    if f.kind in ("stadium","grandstand"): return "steel"
    if f.kind in ("civic","town_hall"): return "stone"
    return "stone"

def orient_poly(poly):
    import shapely as sh
    return sh.orient_polygons(poly)

_GROUND = {}
GROUND_FALLBACK = {
    "port": 3.0, "southampton": 8.0, "bristol": 25.0, "cardiff": 10.0,
    "reading": 40.0, "oxford": 65.0, "london": 12.0, "manchester": 39.0,
}
def ground_at(e,n,city):
    """Use local 5 m DTM when present, with a bounded city datum otherwise."""
    x=math.floor((e-64000)/12000)*12000+64000
    y=math.floor((n+4200)/12000)*12000-4200
    p=SRC/"height"/f"{x}_{y}.h5m"
    if p.exists():
        q=_GROUND.get((x,y))
        if q is None:
            q=np.memmap(p,"<i2",mode="r",shape=(2,2400,2400))[0]
            _GROUND[(x,y)]=q
        i=min(2399,max(0,int((e-x)/5)));j=min(2399,max(0,int((n-y)/5)))
        z0=int(q[j,i])
        if z0!=-32768:return z0*.05
    return GROUND_FALLBACK[city]

def scaled(poly, factor):
    import shapely as sh
    c=poly.centroid
    return sh.affinity.scale(poly,factor,factor,origin=(c.x,c.y))

def mask_poly(m, poly, bottom, top, flags=ROOF|TREE):
    for p in polygons(poly):
        x,y,a,l,w=footprint(p)
        if l<.05 or w<.05 or l>1190 or w>1190: continue
        m.mask(x,y,a,l,w,bottom,top,flags)

def facade(m, poly, lo, hi, col, floors=None, tint=None, max_storeys=48):
    """Restrained repetitive glazing/stone slots on a polygon exterior."""
    if hi-lo<7:return
    col=tint or PALETTE["blueglass"]
    h=hi-lo;step=max(3.15,h/max_storeys)
    for p in polygons(orient_poly(poly)):
        pts=list(p.exterior.coords)
        for a,b in zip(pts,pts[1:]):
            L=lens(a,b)
            if L<2.5:continue
            n=max(1,min(18,int(L/4.7)))
            for k in range(int(h/step)):
                z0=lo+k*step+.72;z1=min(hi-.42,lo+(k+1)*step-.48)
                if z1<=z0:continue
                for j in range(n):
                    u0=(j+.18)/n;u1=(j+.82)/n
                    q0=between(a,b,u0);q1=between(a,b,u1)
                    m.face([z(q0,z0),z(q1,z0),z(q1,z1),z(q0,z1)],tone(col,.72 if j%4 else .88),PANES,CLOSE,scale=2.6)

def block(m, poly, ground, bottom, top, body, roof=None, *, windows=True, lod=LOCAL, tile=BRICK):
    if poly is None or poly.is_empty or top<=bottom+.2:return
    for p in polygons(orient_poly(poly)):
        if p.area<4:continue
        m.block(p,ground+bottom,ground+top,body,roof,tile,SLATE,lod,scale=5.2)
        if windows and top-bottom>8:facade(m,p,ground+bottom+.5,ground+top-.4,body)

def draw_parts(m, root, parts, ground, fallback, color, city):
    usable=[p for p in parts if p.geometry_role=="footprint" and p.geometry is not None and
            p.mapped_dimensions.get("height_m") and p.geometry.area>=5]
    if not usable:return False
    # Use the root as a podium only where component extents leave real gaps.
    if root.geometry_role=="footprint" and root.geometry is not None:
        h=max(7.,min(24.,fallback*.28))
        block(m,root.geometry,ground,0,h,PALETTE["dark"],PALETTE["dark"],windows=False,lod=FAR)
        mask_poly(m,root.geometry,ground-1,ground+fallback+2)
    for p in usable:
        d=p.mapped_dimensions;lo=max(0.,d.get("min_height_m",0.));hi=d["height_m"]
        if hi<=lo+.2 or hi>330:continue
        partground=ground_at(p.easting,p.northing,city)
        colorp=PALETTE["glass"] if p.tags.get("building:material")=="glass" else color
        roof=colorp
        block(m,p.geometry,partground,lo,hi,colorp,roof,windows=hi-lo>10,lod=FAR if hi>60 else LOCAL,
              tile=ZINC if colorp==PALETTE["glass"] else BRICK)
        if p.tags.get("roof:shape")=="pyramidal" and d.get("roof_height_m",0)>5:
            pyramid(m,p.geometry,partground+hi-d["roof_height_m"],partground+hi,colorp)
    return True

def pyramid(m,poly,lo,hi,col):
    """Small author-drawn cap, using only the footprint's oriented rectangle."""
    x,y,a,l,w=footprint(poly)
    if l<2 or w<2 or hi<=lo:return
    # Four roof hips to a point just below the recorded tip.
    u=(math.cos(a),math.sin(a));v=(-u[1],u[0]);cx,cy=x,y
    corners=[(cx+s*u[0]*l*.5+t*v[0]*w*.5,cy+s*u[1]*l*.5+t*v[1]*w*.5) for s,t in ((-1,-1),(1,-1),(1,1),(-1,1))]
    apex=(cx,cy)
    for i in range(4):
        p,q=corners[i],corners[(i+1)%4]
        m.face([z(p,lo),z(q,lo),z(apex,hi)],tone(col,1.08 if i%2 else .91),ZINC,FAR,scale=4)

def simple_building(m,f,ground,fallback,style,city):
    parts=list(descendants(DB,f.uid))
    if style=="stadium" or (f.kind in ("stadium","grandstand") and style!="aquatics"):
        return stadium(m,f,parts,ground,fallback,city)
    poly=f.footprint if f.footprint is not None else (f.geometry if f.geometry_role=="footprint" else None)
    if poly is None:return 0,"no footprint"
    col=PALETTE[material(f)];tag=f.mapped_dimensions
    obs=observation(SURVEYS,f.uid)
    observed=(obs.get("supported_top_m") if obs and (obs.get("supported_top_m") or 0)>12 else None)
    mapped=tag.get("height_m")
    h=mapped or observed or fallback
    height_basis="mapped height" if mapped else "paired height observation" if observed else "authored fallback height"
    h=max(5.,min(315.,float(h)))
    base=ground
    if style=="gherkin":
        # The glazed drum is narrower at street level, swells at the middle,
        # then tapers into a long curved crown.
        p=max(polygons(poly),key=lambda q:q.area,default=poly)
        mask_poly(m,p,base-1,base+h+2)
        block(m,scaled(p,.74),base,0,8,PALETTE["dark"],PALETTE["dark"],windows=False,lod=FAR,tile=ZINC)
        rings=24
        def profile(t):
            if t<.39:return .74+.26*math.sin((t/.39)*math.pi/2)
            return 1.-.39*((t-.39)/.61)**.82
        for k in range(rings):
            z0=h*k/rings;z1=h*(k+1)/rings
            p0,p1=scaled(p,profile(k/rings)),scaled(p,profile((k+1)/rings))
            a0=list(p0.exterior.coords);a1=list(p1.exterior.coords)
            for a,b,c,d in zip(a0,a0[1:],a1[1:],a1):
                m.face([z(a,base+z0),z(b,base+z0),z(c,base+z1),z(d,base+z1)],tone(col,.78+(k%4)*.05),PANES,FAR,scale=5)
                if k%4==0 and lens(a,b)>2.2:
                    beam(m,z(a,base+z0),z(c,base+z1),.12,PALETTE["dark"],d=.1,lod=CLOSE,sides=4)
            if k%3==0:
                for a,b in zip(a1,a1[1:]):m.wall(a,b,base+z1,base+z1+.24,PALETTE["white"],ZINC,FAR,ao=False)
        cap=scaled(p,.61)
        m.plate(cap,base+h,PALETTE["steel"],ZINC,FAR)
        return 1,"mapped 180 m height / authored tapered and rounded shell"
    if style=="camera":
        p=max(polygons(poly),key=lambda q:q.area,default=poly);x,y,a,l,w=footprint(p)
        mask_poly(m,p,base-1,base+h+2)
        drum=p.buffer(-max(1.2,min(l,w)*.13))
        if drum.is_empty:drum=p
        block(m,drum,base,0,5,PALETTE["stone"],None,lod=FAR)
        block(m,drum,base,5,17,PALETTE["lightstone"],None,lod=FAR)
        band(m,(x,y),min(l,w)*.36,base+17,1.2,PALETTE["stone"],FAR,16,a)
        # Segmented shallow dome as stacked circular rings and a top lantern.
        r=min(l,w)*.33
        last=circle((x,y),r,20,a)
        for n in range(1,9):
            z0=base+17+(h-17)*(n-1)/8;z1=base+17+(h-17)*n/8
            r1=r*math.sqrt(max(.015,1-(n/8)**2))
            now=circle((x,y),r1,20,a)
            for j,(p0,p1) in enumerate(zip(last,last[1:]+last[:1])):
                q0,q1=now[j],now[(j+1)%20]
                m.face([z(p0,z0),z(p1,z0),z(q1,z1),z(q0,z1)],tone(PALETTE["stone"],.95 if j%2 else 1.05),FLINT,FAR)
            last=now
        m.plate(sh_poly(last),base+h,PALETTE["stone"],SLATE,FAR)
        return 1,"mapped outline / authored dome"
    if style=="tower":
        p=max(polygons(poly),key=lambda q:q.area,default=poly)
        x,y,a,l,w=footprint(p);h=max(12.,float(tag.get("height_m") or fallback))
        mask_poly(m,p,base-1,base+h+5)
        block(m,p,base,0,h*.78,PALETTE["stone"],None,windows=True,lod=FAR)
        upper=scaled(p,.78)
        block(m,upper,base,h*.75,h,PALETTE["lightstone"],PALETTE["dark"],windows=False,lod=FAR)
        # Small corner turrets and parapet establish the square tower crown.
        u=(math.cos(a),math.sin(a));v=(-u[1],u[0])
        for s in (-1,1):
            for t in (-1,1):
                q=(x+s*l*.31*u[0]+t*w*.31*v[0],y+s*l*.31*u[1]+t*w*.31*v[1])
                r=max(1.2,min(2.2,w*.095));tp=sh_box(q[0]-r,q[1]-r,q[0]+r,q[1]+r)
                block(m,tp,base,h*.89,h+3.4,PALETTE["stone"],PALETTE["stone"],windows=False,lod=FAR)
        return 1,height_basis+" with authored tower crown"
    if style in ("millennium","aquatics"):
        p=max(polygons(poly),key=lambda q:q.area,default=poly);x,y,a,l,w=footprint(p)
        h=float(tag.get("height_m") or fallback)
        eaves=min(h*.58,18.) if style=="millennium" else min(h*.47,12.)
        mask_poly(m,p,base-1,base+h+2)
        basecol=PALETTE["stone"] if style=="millennium" else PALETTE["dark"]
        block(m,p,base,0,eaves,basecol,None,windows=False,lod=FAR,tile=RENDER)
        # Author the long hull/wave roof from the mapped footprint axis.
        n=22;prev=None
        for i in range(n+1):
            t=-.5+i/n;px=x+t*l*math.cos(a);py=y+t*l*math.sin(a)
            wave=max(0.,math.sin(math.pi*i/n))
            ridge=eaves+min((17. if style=="millennium" else 18.),h-eaves)*wave**(.62 if style=="millennium" else .72)
            left=(px+.5*w*math.sin(a),py-.5*w*math.cos(a),base+eaves)
            right=(px-.5*w*math.sin(a),py+.5*w*math.cos(a),base+eaves)
            crown=(px,py,base+ridge);cur=(left,right,crown)
            if prev:
                colroof=PALETTE["steel"] if style=="aquatics" else PALETTE["brick"]
                for j in (0,1):m.face([prev[j],cur[j],cur[2],prev[2]],tone(colroof,.92 if i%3 else 1.06),ZINC,FAR,scale=9)
                beam(m,cur[0],cur[2],.35,PALETTE["dark"],d=.28,lod=FAR)
                beam(m,cur[1],cur[2],.35,PALETTE["dark"],d=.28,lod=FAR)
            prev=cur
        return 1,"mapped outline with authored hull/wave roof"
    if style=="powerhouse":
        # Four original brick chimney stacks are still present. The building
        # parts provide their plan; the listed height is the skyline cap.
        if draw_parts(m,f,parts,base,h,PALETTE["brick"],city):
            stacks=[p for p in parts if p.geometry.area<500 and p.geometry.area>80 and
                    (p.mapped_dimensions.get("height_m") or 0)>=45]
            if len(stacks)>=4:
                for p in sorted(stacks,key=lambda a:a.easting)[:4]:
                    x,y,a,l,w=footprint(p.geometry);r=max(4.,min(6.,.3*min(l,w)))
                    shaft=sh_box(x-r,y-r,x+r,y+r)
                    block(m,shaft,base,20,101,PALETTE["brick"],None,windows=False,lod=FAR)
                    band(m,(x,y),r*.93,base+100,1.4,PALETTE["dark"],FAR,8,a)
                    mask_poly(m,shaft,base+20,base+103)
            return 8,"mapped parts + four extant stacks"
    if style=="bt":
        # London tower: slender concrete shaft, glazed upper hospitality floors
        # and short summit mast. The relay dishes are no longer present.
        p=max(polygons(poly),key=lambda q:q.area,default=poly);x,y,a,l,w=footprint(p)
        h=float(tag.get("height_m") or fallback);radius=max(4.8,min(6.0,.32*min(l,w)))
        shaft=sh_poly(circle((x,y),radius,20,a));deck=sh_poly(circle((x,y),radius*1.25,20,a))
        mask_poly(m,shaft,base-1,base+h+2)
        block(m,shaft,base,0,151,PALETTE["lightstone"],None,windows=False,lod=FAR)
        block(m,deck,base,151,177,PALETTE["blueglass"],PALETTE["dark"],windows=True,lod=FAR,tile=ZINC)
        for level in (152,158,164,170,176):
            band(m,(x,y),radius*1.25,base+level,.65,PALETTE["white"],FAR,20,a,ZINC)
        beam(m,z((x,y),base+177),z((x,y),base+h),.55,PALETTE["steel"],d=.55,lod=FAR,sides=8)
        for aa in (0,math.pi/2,math.pi,3*math.pi/2):
            q=(x+radius*1.28*math.cos(aa),y+radius*1.28*math.sin(aa))
            beam(m,z(q,base+171),z((x,y),base+177),.16,PALETTE["dark"],d=.14,lod=FAR,sides=4)
        return 3,"mapped 188.4 m top; authored shaft and glazed top"
    if draw_parts(m,f,parts,base,h,col,city):
        return len(parts),"mapped building parts"
    # Landmarks with no mapped height use local paired height evidence when
    # it is stable, with a conservative style fallback otherwise.
    top=tag.get("height_m") or h
    if style=="highrise" or f.kind=="highrise":
        p=max(polygons(poly),key=lambda q:q.area,default=poly)
        mask_poly(m,p,base-1,base+top+2)
        if f.tags.get("roof:shape")=="pyramidal" and f.mapped_dimensions.get("roof_height_m"):
            e=top-f.mapped_dimensions["roof_height_m"]
        else:e=top
        block(m,p,base,0,e,col,col,windows=True,lod=FAR,tile=ZINC if col==PALETTE['glass'] else BRICK)
        if e<top:pyramid(m,p,base+e,base+top,col)
        return 1,height_basis
    # Broad civic halls are rendered as restrained blocks with a strong roof
    # silhouette and simple repeated bays. No false church/ruin treatment.
    for p in polygons(poly):
        if p.area<15:continue
        top=max(8.,top)
        roofcol=PALETTE["dark"] if style=="civic" else PALETTE["stone"]
        block(m,p,base,0,top,col,roofcol,windows=True,lod=FAR if top>30 else LOCAL)
        if style=="civic" and top>23:
            x,y,a,l,w=footprint(p); tower_w=min(12.,max(5.,w*.19));cx=x+l*.20*math.cos(a);cy=y+l*.20*math.sin(a)
            tp=sh_box(cx-tower_w/2,cy-tower_w/2,cx+tower_w/2,cy+tower_w/2)
            block(m,tp,base,top*.58,top+min(10.,top*.22),PALETTE["stone"],PALETTE["stone"],windows=False,lod=FAR)
        mask_poly(m,p,base-1,base+top+3)
    return 1,height_basis

def sh_poly(coords):
    import shapely as sh
    return sh.Polygon(coords)
def sh_box(a,b,c,d):
    import shapely as sh
    return sh.box(a,b,c,d)

def stadium(m,f,parts,ground,height,city):
    min_stand_area=2500 if f.uid=="w1287329038" else 900
    stands=[p for p in parts if p.kind in ("stadium","grandstand") and
            p.geometry_role=="footprint" and p.geometry.area>min_stand_area]
    if not stands and f.geometry_role=="footprint":stands=[f]
    roofs={
        "w1287329038":(54.,32.,"#aeb7ba"),
        "w68424396":(35.,18.,"#89969b"),
        "w486297861":(52.,25.,"#939b9b"),
        "w99403577":(52.,25.,"#727c82"),
        "w26329734":(50.,25.,"#818a90"),
    }
    total,stand_h,col=roofs.get(f.uid,(height,height*.52,"#859198"))
    colour=tuple(int(col[i:i+2],16) for i in (1,3,5))
    shell=(134,145,150) if f.uid=="w1287329038" else (105,119,128)
    seatcol={"w1287329038":(151,42,43),"w68424396":(51,91,151),
             "w99403577":(150,46,45),"w26329734":(55,116,173),
             "w486297861":(101,112,119)}.get(f.uid,(91,106,122))
    centre=f.geometry.centroid if f.geometry is not None else None
    if centre is None or centre.is_empty:
        centre=stands[0].geometry.centroid if stands else None
    done=0
    for p in stands:
        geom=p.geometry
        if not geom.is_valid:continue
        g=ground_at(p.easting,p.northing,city)
        x,y,a,l,w=footprint(geom)
        roof_top=total
        stand_top=min(roof_top-4,max(12.,stand_h))
        # The mapped stands form separate open sides around the playing area.
        # Keep the seating bowl low and use a thin canopy sheet instead of
        # extruding the roof footprint into a tall solid box.
        block(m,geom,g,0,stand_top,shell,None,windows=False,lod=FAR,tile=RENDER)
        for lev in (stand_top*.38,stand_top*.67,stand_top*.9):
            for poly in polygons(geom):
                pts=list(poly.exterior.coords)
                for a0,b0 in zip(pts,pts[1:]):
                    if lens(a0,b0)>4:m.wall(a0,b0,g+lev,g+lev+.7,(178,184,185),RENDER,FAR,ao=False)
        # Individual terrace rows face the open pitch. Prefer inner-ring edges
        # where available; otherwise use the long edges nearest the stadium
        # centre. This adds a readable seating bowl at low views.
        for poly in polygons(geom):
            rings=[list(poly.exterior.coords)]+[list(r.coords) for r in poly.interiors]
            edges=[]
            for ring in rings:
                for a0,b0 in zip(ring,ring[1:]):
                    run=lens(a0,b0)
                    if run<14:continue
                    mid=between(a0,b0,.5)
                    dist=math.hypot(mid[0]-centre.x,mid[1]-centre.y) if centre else 1e6
                    edges.append((dist,run,a0,b0))
            if not edges:continue
            nearest=min(q[0] for q in edges)
            for dist,run,a0,b0 in edges:
                if dist>nearest+5 or run<max(18.,.17*l):continue
                mid=between(a0,b0,.5)
                vx,vy=mid[0]-centre.x,mid[1]-centre.y
                norm=max(.01,math.hypot(vx,vy));vx/=norm;vy/=norm
                rows=max(8,min(24,int(min(w,32.)/.82)))
                for rowi in range(rows):
                    inset=.30+rowi*.42;level=g+2.2+rowi*.78
                    aa=(a0[0]+vx*inset,a0[1]+vy*inset)
                    bb=(b0[0]+vx*inset,b0[1]+vy*inset)
                    beam(m,z(aa,level),z(bb,level),.28,seatcol,d=.42,lod=CLOSE,tile=RENDER,cap=False)
        # A thin mapped canopy preserves the pitch opening. Trusses follow the
        # oriented stand axes, so they stay inside the roof rather than
        # projecting sideways across nearby streets or the river.
        expanded=geom.buffer(1.4,join_style="mitre")
        if expanded.is_empty:expanded=geom
        for canopy in polygons(expanded):
            m.plate(canopy,g+roof_top,colour,ZINC,FAR,scale=10)
            ring=list(canopy.exterior.coords)
            for a0,b0 in zip(ring,ring[1:]):
                if lens(a0,b0)>5:m.wall(a0,b0,g+roof_top-.75,g+roof_top+.1,(91,105,112),ZINC,FAR,ao=False)
        u=(math.cos(a),math.sin(a));v=(-u[1],u[0])
        ribs=max(4,min(16,int(l/18)))
        for j in range(ribs):
            along=-.40*l+j*(.80*l/max(1,ribs-1))
            p0=(x+u[0]*along-v[0]*w*.38,y+u[1]*along-v[1]*w*.38)
            p1=(x+u[0]*along+v[0]*w*.38,y+u[1]*along+v[1]*w*.38)
            beam(m,z(p0,g+stand_top),z(p1,g+roof_top),.65,(217,221,219),d=.45,lod=FAR,cap=False)
            beam(m,z(p0,g+roof_top),z(p1,g+roof_top),.45,(217,221,219),d=.35,lod=FAR,cap=False)
        for poly in polygons(geom):
            pts=list(poly.exterior.coords)
            for a0,b0 in zip(pts,pts[1:]):
                if lens(a0,b0)>18:
                    beam(m,z(a0,g+stand_top-2),z(b0,g+stand_top-2),.42,(186,193,194),d=.34,lod=CLOSE,cap=False)
        mask_poly(m,geom,g-1,g+roof_top+1)
        done+=1
    if f.uid=="w1287329038":
        # The venue publishes four 90 m roof masts. Place them symmetrically
        # outside the mapped stand ring, with cable stays reaching the canopy.
        rootpoly=f.geometry
        cx,cy,ang,rl,rw=footprint(rootpoly)
        u=(math.cos(ang),math.sin(ang));v=(-u[1],u[0])
        for sa in (-1,1):
            for sb in (-1,1):
                mx=cx+u[0]*sa*rl*.22+v[0]*sb*rw*.54
                my=cy+u[1]*sa*rl*.22+v[1]*sb*rw*.54
                mastbase=ground_at(mx,my,city)
                tip=(mx+u[0]*sa*2.0,my+u[1]*sa*2.0)
                foot=(mx-u[0]*sa*2.5,my-u[1]*sa*2.5)
                beam(m,z(foot,mastbase),z(tip,mastbase+90),2.5,(224,227,226),d=2.1,lod=FAR,sides=6)
                for ca,cb in ((-1,-1),(-1,1),(1,-1),(1,1)):
                    anchor=(mx+u[0]*ca*rl*.12+v[0]*cb*rw*.27,
                            my+u[1]*ca*rl*.12+v[1]*cb*rw*.27)
                    beam(m,z(anchor,mastbase+roof_top*.90),z(tip,mastbase+88),.22,(211,216,215),d=.16,lod=FAR,sides=4)
                m.segment(foot,tip,5,mastbase-1,mastbase+92,ROOF|TREE)
    return done,"mapped individual stand footprints"

def spinnaker(m,f,g):
    x,y=f.easting,f.northing;h=170.
    _,_,ang,_,_=footprint(f.geometry)
    u=(math.cos(ang),math.sin(ang));v=(-u[1],u[0])
    def P(a,b):return x+u[0]*a+v[0]*b,y+u[1]*a+v[1]*b
    # The port landmark is explicitly shaped as three inclined legs, a slim
    # central mast and two open sail blades. All surfaces are authored meshes.
    pts=[]
    base=[(-8,-4),(8,-4),(0,9)]
    for bx,by in base:
        top=(bx*.24,by*.24)
        p0=P(bx,by);p1=P(*top)
        beam(m,z(p0,g),z((p0[0]+(p1[0]-p0[0])*.42,p0[1]+(p1[1]-p0[1])*.42),g+67),1.9,PALETTE["white"],d=1.5,lod=FAR,sides=6)
        beam(m,z((p0[0]+(p1[0]-p0[0])*.42,p0[1]+(p1[1]-p0[1])*.42),g+67),z(p1,g+140),1.1,PALETTE["white"],d=.9,lod=FAR,sides=6)
        pts.append(p1)
    # Mast and three cross galleries.
    mast=sh_poly([P(-1.5,-1.5),P(1.5,-1.5),P(1.5,1.5),P(-1.5,1.5)])
    block(m,mast,g,4,157,PALETTE["white"],PALETTE["white"],windows=False,lod=FAR)
    beam(m,z(P(0,0),g+157),z(P(0,0),g+h),.65,PALETTE["white"],d=.55,lod=FAR,sides=6)
    for zz,rad in ((96,8.2),(102,8.5),(108,8.2)):
        band(m,(x,y),rad,g+zz,1.25,PALETTE["blueglass"],FAR,24,ang,ZINC)
    # Swept sheet-like sails, with paired edge ribs. Broad mid-height belly
    # and narrow crowns make a recognisable tower outline at distance.
    levels=(18,35,55,78,102,126,148,164)
    outer=(7,10,15,22,27,27,19,7)
    inner=(1.2,2,3.2,4.3,5.2,5.6,4.1,1.2)
    for side in (-1,1):
        edge_a=[];edge_b=[]
        for zz,ro,ri in zip(levels,outer,inner):
            edge_a.append(z(P(side*ri,-2.5+zz*.018),g+zz))
            edge_b.append(z(P(side*ro,2.0+zz*.055),g+zz))
        for k in range(len(levels)-1):
            m.face([edge_a[k],edge_b[k],edge_b[k+1],edge_a[k+1]],(201,208,205),ZINC,FAR,scale=12)
            beam(m,edge_a[k],edge_a[k+1],.63,PALETTE["white"],d=.48,lod=FAR,sides=5)
            beam(m,edge_b[k],edge_b[k+1],.83,PALETTE["white"],d=.62,lod=FAR,sides=5)
        for k in (1,3,5):beam(m,edge_a[k],edge_b[k],.34,PALETTE["white"],d=.28,lod=FAR,sides=4)
    # Low triangular visitor building and roof are retained from the map.
    if f.geometry is not None:block(m,f.geometry,g,0,8,PALETTE["lightstone"],PALETTE["white"],windows=False,lod=FAR)
    mask_poly(m,f.geometry,g-1,g+8)
    m.mask(x,y,ang,56,56,g-1,g+h+2,ROOF|TREE)
    return 1,"OSM footprint, mapped 170 m height, authored sail structure"

def oriented_box(cx,cy,u,v,length,width):
    return sh_poly([(cx+s*u[0]*length*.5+t*v[0]*width*.5,
                     cy+s*u[1]*length*.5+t*v[1]*width*.5)
                    for s,t in ((-1,-1),(1,-1),(1,1),(-1,1))])

def crane(m, x,y, ground, quay_angle, height_m=63.78, reach=77.):
    """Port gantry on the quay axis with a perpendicular waterward boom."""
    u=(math.cos(quay_angle),math.sin(quay_angle))
    v=(-u[1],u[0])  # quay's inland normal; negative v points over the water
    def P(a,b):return x+u[0]*a+v[0]*b,y+u[1]*a+v[1]*b
    leg_h=height_m*.78;span=42.;portal=14.
    col=(193,171,82);dark=(77,90,94)
    # The four feet straddle the rail portal on the dry quay. Portal frames
    # span the shore, while the 77 m jib projects perpendicular over water.
    for t in (-span/2,span/2):
        for b in (0.,portal):
            p=P(t,b);q=P(t*.84,b*.70+portal*.15)
            beam(m,z(p,ground+4),z(q,ground+leg_h),2.35,col,d=2.15,lod=FAR,sides=4)
            beam(m,z(P(t-4,b),ground+5),z(P(t+4,b),ground+5),1.25,dark,d=.95,lod=FAR)
            beam(m,z(P(t-5,b),ground+18),z(P(t+5,b),ground+leg_h-5),.5,dark,d=.4,lod=FAR)
            beam(m,z(P(t+5,b),ground+18),z(P(t-5,b),ground+leg_h-5),.5,dark,d=.4,lod=FAR)
        beam(m,z(P(t,0),ground+18),z(P(t,portal),ground+18),1.0,col,d=.8,lod=FAR)
        beam(m,z(P(t,0),ground+leg_h),z(P(t,portal),ground+leg_h),2.2,col,d=1.8,lod=FAR)
    for b in (0.,portal):
        beam(m,z(P(-span/2,b),ground+5),z(P(span/2,b),ground+5),1.0,dark,d=.8,lod=FAR)
        beam(m,z(P(-span/2,b),ground+leg_h),z(P(span/2,b),ground+leg_h),1.8,col,d=1.4,lod=FAR)
    # Main lattice jib and counter-jib are both perpendicular to the rail.
    for t in (-6.,6.):
        beam(m,z(P(t,0),ground+leg_h),z(P(t,-reach),ground+height_m),2.0,col,d=1.55,lod=FAR)
        beam(m,z(P(t,0),ground+leg_h-4),z(P(t,-reach),ground+height_m-4),1.2,dark,d=.9,lod=FAR)
        beam(m,z(P(t,portal),ground+leg_h),z(P(t,27),ground+height_m*.94),1.55,dark,d=1.2,lod=FAR)
    for b in range(int(-reach+8),1,12):
        beam(m,z(P(-6,b),ground+leg_h+(height_m-leg_h)*(-b/reach)),
             z(P(6,b),ground+leg_h+(height_m-leg_h)*(-b/reach)),.5,col,d=.4,lod=FAR)
    cab=oriented_box(*P(0,5),u,v,9.,6.)
    block(m,cab,ground,leg_h-4,leg_h+2,PALETTE["steel"],PALETTE["blueglass"],windows=False,lod=FAR)
    # Water-side trolley and a short suspended spreader/hook.
    for t in (-4.5,-1.5,1.5,4.5):
        beam(m,z(P(t,-reach*.82),ground+height_m-2),z(P(t,-reach*.82),ground+8),.12,dark,d=.1,lod=FAR,sides=4)
    beam(m,z(P(-5,-reach*.82),ground+8),z(P(5,-reach*.82),ground+8),.9,col,d=.65,lod=FAR)
    m.mask(x,y,quay_angle,span+12,portal+18,ground,ground+height_m+2,ROOF|TREE)
    m.segment(P(0,0),P(0,-reach),18,ground,ground+height_m+2,ROOF|TREE)

def cargo_yard(m):
    """Author a restrained, replaceable terminal container-yard texture."""
    # This line follows the mapped water edge beside the DP World terminal.
    # The four bases are offset 18–24 m inland; their boom direction is the
    # opposite, into the mapped water polygon.
    shore=((437797.5,112377.5),(437969.4,112261.2),
           (438141.4,112145.0),(438313.3,112028.7))
    qx=sum(p[0] for p in shore)/len(shore);qy=sum(p[1] for p in shore)/len(shore)
    theta=math.atan2(shore[-1][1]-shore[0][1],shore[-1][0]-shore[0][0])
    u=(math.cos(theta),math.sin(theta));v=(-u[1],u[0])
    def P(a,b):return qx+u[0]*a+v[0]*b,qy+u[1]*a+v[1]*b
    # Weed out mapped buildings, roads, woodland and water before filling the
    # open yard. If the optional source tile is absent, the bounded authored
    # footprint below remains the fallback geometry.
    obstacles=None
    try:
        from bake.maps import read as read_layers
        db,_=read_layers(SRC.parent/"layers",436000,103800)
        import shapely as sh
        pieces=[]
        for k in (*range(1,20),70,71,46,76):
            if k not in db:continue
            geoms=db[k][0]
            bounds=sh.bounds(geoms)
            keep=(bounds[:,0]<439000)&(bounds[:,2]>437400)&(bounds[:,1]<112900)&(bounds[:,3]>111500)
            pieces.extend(geoms[keep].tolist())
        obstacles=sh.STRtree(pieces) if pieces else None
    except (OSError,ValueError,ImportError):
        obstacles=None
    palette=((180,68,52),(50,91,127),(57,119,107),(163,143,105),
             (121,126,126),(187,119,48),(67,90,111),(153,75,64))
    made=0
    for row,b in enumerate(range(48,269,12)):
        for col,a in enumerate(range(-315,316,22)):
            # Leave broad transfer aisles and stagger gaps between container
            # blocks; a fixed pattern makes each rebuild identical.
            if (row*13+col*7)%17 in (0,1):continue
            for side in (-1,1):
                aa=a+(4 if (row+side)%2 else -4)
                bb=b+side*1.5
                cx,cy=P(aa,bb)
                length=6.1 if (row*3+col+side)%7==0 else 12.2
                width=2.45
                footprint_poly=oriented_box(cx,cy,u,v,length,width)
                if obstacles is not None and len(obstacles.query(footprint_poly,predicate="intersects")):
                    continue
                g=ground_at(cx,cy,"southampton")
                levels=1+((row*5+col*3+side)%4)
                top=levels*2.6
                tint=palette[(row*3+col+side)%len(palette)]
                block(m,footprint_poly,g,0,top,tint,tone(tint,.88),windows=False,lod=FAR,tile=RENDER)
                if levels>1:
                    for level in range(1,levels):
                        for sign in (-1,1):
                            a0=P(aa-length*.48,bb+sign*width*.5)
                            b0=P(aa+length*.48,bb+sign*width*.5)
                            m.wall(a0,b0,g+level*2.6-.05,g+level*2.6+.04,(55,63,66),RENDER,LOCAL,ao=False)
                made+=1
    yard=sh_poly([P(-390,25),P(390,25),P(390,315),P(-390,315)])
    mask_poly(m,yard,-2,38,TREE)
    return made,theta

def sh_box(a,b,c,d):
    import shapely as sh
    return sh.box(a,b,c,d)

def add_crane_group(m):
    # The official port position and ABP berth diagram place the active
    # container terminal at the west end of Southampton Western Docks. These
    # four prominent cranes are distributed along its mapped quayside axis.
    shore=((437797.5,112377.5),(437969.4,112261.2),
           (438141.4,112145.0),(438313.3,112028.7))
    theta=math.atan2(shore[-1][1]-shore[0][1],shore[-1][0]-shore[0][0])
    inland=(-math.sin(theta),math.cos(theta))
    anchors=tuple((x+18*inland[0],y+18*inland[1]) for x,y in shore)
    for x,y in anchors:
        crane(m,x,y,ground_at(x,y,"southampton"),theta,63.78,77.)
    return anchors,theta

def main():
    global DB,SURVEYS
    DB=connect(DBPATH);SURVEYS=connect_surveys(SURVEYPATH)
    model=Model();audit=[];exclude=set()
    for uid,(expected,style,fallback) in ROOTS.items():
        f=get(DB,uid)
        if not f:raise RuntimeError("Missing source feature "+uid)
        if f.alias_of:raise RuntimeError("Duplicate/aliased source feature "+uid)
        if f.prior_placements:raise RuntimeError((uid,"already has bespoke placement",f.prior_placements))
        group=list(descendants(DB,uid));exclude.add(uid)
        prior=[q.uid for q in group if q.prior_placements]
        if prior:raise RuntimeError((uid,"linked components already have bespoke placements",prior))
        exclude.update(q.uid for q in group)
        before=model.tris.copy();center=(f.easting,f.northing)
        city=("port" if uid in ("r11106560","w32394291") else
              "southampton" if uid in ("r3369797","w508688901") else
              "bristol" if uid in ("w22751075","w4309554","w94826517") else
              "cardiff" if uid in ("w1287329038","w68424396","w987017194","r11222910") else
              "reading" if uid=="w96173955" else "oxford" if uid=="w4884600" else
              "london" if uid in ("w31110737","w5986754","w4959489","w5022282","w4965216","w486297861","w1169737833") else "manchester")
        ground=ground_at(*center,city)
        if style=="spinnaker":n,basis=spinnaker(model,f,ground)
        else:n,basis=simple_building(model,f,ground,fallback,style,city)
        audit.append({"uid":uid,"name":f.name or expected,"kind":f.kind,"style":style,
            "center_bng":[round(center[0],2),round(center[1],2)],"geometry_role":f.geometry_role,
            "area_m2":round(f.area_m2 or 0,1),"ground_m":round(ground,2),
            "mapped_height_m":f.mapped_dimensions.get("height_m"),
            "basis":basis,"parts_seen":len(group),"parts_rendered":n,
            "triangles_by_lod":[a-b for a,b in zip(model.tris,before)]})
    crane_before=model.tris.copy();crane_forms=model.forms
    crane_anchors,quay_angle=add_crane_group(model)
    audit.append({"uid":"authored:southampton-dp-world-cranes","name":"Southampton container terminal quay cranes",
        "kind":"gantry_crane","style":"port_group","center_bng":[438055,112203],
        "anchors_bng":[[round(x,1),round(y,1)] for x,y in crane_anchors],
        "ground_m":[round(ground_at(x,y,"southampton"),2) for x,y in crane_anchors],
        "quay_angle_deg":round(math.degrees(quay_angle),2),
        "basis":"bases follow mapped water edge with booms over water; Port Users Guide jib top 63.78 m above quay and 77 m outreach",
        "parts_seen":4,"parts_rendered":4,"forms":model.forms-crane_forms,
        "triangles_by_lod":[a-b for a,b in zip(model.tris,crane_before)]})
    yard_before=model.tris.copy();yard_forms=model.forms
    containers,yard_angle=cargo_yard(model)
    audit.append({"uid":"authored:southampton-container-yard","name":"Southampton terminal container rows",
        "kind":"container_yard","style":"procedural_rows","center_bng":[438055,112203],
        "containers":containers,"quay_angle_deg":round(math.degrees(yard_angle),2),"forms":model.forms-yard_forms,
        "basis":"procedural 20 ft and 40 ft box stacks aligned to mapped quay; local roads, buildings, woodland and water left clear",
        "triangles_by_lod":[a-b for a,b in zip(model.tris,yard_before)]})
    OUT.mkdir(parents=True,exist_ok=True)
    model.save(OUT)
    (OUT/"exclude.json").write_text(json.dumps(sorted(exclude),indent=2)+"\n")
    (OUT/"audit.json").write_text(json.dumps({"schema":1,"crs":"EPSG:27700","elements":audit,
        "summary":{"landmarks":len(ROOTS),"authored_cranes":4,"authored_containers":containers,"pages":len(model.pages),
                   "triangles_by_lod":model.tris,"forms":model.forms}},indent=2)+"\n")
    DB.close();SURVEYS.close()

if __name__=="__main__":main()
