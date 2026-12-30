"""Build a small, metric coastal-landmark evidence pack from local Atlas data.

Inputs are the local Atlas layer tiles, cached regional OSM PBFs and paired
1 m CEH DTM/DSM.  No network access is needed.  The export intentionally keeps
mapped evidence separate from interpreted names and measurements.
"""
from __future__ import annotations

import argparse
import csv
import json
import math
import os
from pathlib import Path
import sys

import numpy as np
import rasterio
from pyproj import Transformer
import shapely as sh
from shapely.geometry import Point, LineString, box, mapping

try:
    import osmium
except ImportError:
    osmium = None

ROOT = Path(__file__).resolve().parents[3]
ATLAS = ROOT
CACHE_ROOT = Path(os.environ.get("XC_CACHE", "cache"))
LAYERS = CACHE_ROOT.parent / "layers"
RASTER_DTM = CACHE_ROOT / "ceh/dtm.tif"
RASTER_DSM = CACHE_ROOT / "ceh/dsm.tif"
OUT = CACHE_ROOT / "monuments/searocks"
TRANSFORM = Transformer.from_crs(4326, 27700, always_xy=True)

# The first six points are from named OSM nodes in the locally cached Dorset
# extract.  Freshwater rock linework and Nefyn anchors come from their local
# county extracts.  Coordinates are BNG to centimetres at extraction time.
SITES = [
    {"key":"durdle_door", "name":"Durdle Door", "region":"dorset", "anchor_id":211011706, "e":380506.81, "n":80201.58, "radius":520, "kind":"arch marker; local cliff split is a separate candidate aperture trace"},
    {"key":"man_o_war_cove", "name":"Man o' War Cove", "region":"dorset", "anchor_id":1325592213, "e":380768.12, "n":80229.63, "radius":600, "kind":"bay marker"},
    {"key":"stair_hole", "name":"Stair Hole", "region":"dorset", "anchor_id":2128418334, "e":382215.99, "n":79851.27, "radius":420, "kind":"locality marker; coordinate re-resolved from tagged OSM node at build"},
    {"key":"lulworth_cove", "name":"Lulworth Cove", "region":"dorset", "anchor_id":29219024, "e":382648.08, "n":79794.77, "radius":750, "kind":"bay marker"},
    {"key":"bats_head", "name":"Bat's Head", "region":"dorset", "anchor_id":5011287121, "e":379500.12, "n":80360.60, "radius":600, "kind":"cape marker"},
    {"key":"mupe_bay", "name":"Mupe Bay / Mupe Rocks", "region":"dorset", "anchor_id":4478900294, "e":384373.66, "n":79791.49, "radius":800, "kind":"bay marker; mapped bare-rock areas included if present"},
    {"key":"old_harry", "name":"Old Harry Rocks", "region":"dorset", "anchor_id":14383131, "e":405513.33, "n":82528.66, "radius":850, "kind":"stack group marker; surrounding mapped exposed-rock geometry retained"},
    {"key":"pinnacles", "name":"The Pinnacle / Little Pinnacle area", "region":"dorset", "anchor_id":None, "e":405251.57, "n":81958.87, "radius":520, "kind":"approximate neighborhood anchor only; National Trust trail map labels the stacks but no distinct local OSM/OS footprint was verified"},
    {"key":"freshwater_bay", "name":"Freshwater Bay / Mermaid Rock / Stag Rock", "region":"isle-of-wight", "anchor_id":None, "e":434920.0, "n":85540.0, "radius":750, "kind":"bay; named rock coastlines have their own OSM way geometries"},
    {"key":"st_catherines", "name":"St Catherine's Point", "region":"isle-of-wight", "anchor_id":None, "e":449520.0, "n":75710.0, "radius":650, "kind":"rocky point / mapped cliff belt"},
    {"key":"nefyn", "name":"Nefyn and Porth Dinllaen", "region":"wales", "anchor_id":29207883, "e":230793.33, "n":340551.68, "radius":1500, "kind":"bay and rocky headland; no named standalone stack verified"},
]

OSM_NAMES = {
    "dorset": {"Durdle Door", "Lulworth Cove", "Man o' War Cove", "Stair Hole", "Bat’s Head", "Bat's Head", "Mupe Bay", "Old Harry Rocks"},
    "isle-of-wight": {"Freshwater Bay", "Mermaid Rock", "Stag Rock"},
    "wales": {"Nefyn", "Porth Dinllaen"},
}

KIND = {27:"osm_natural_cliff", 46:"osm_surface_water", 49:"osm_exposed_surface", 78:"os_tidal_water", 79:"os_foreshore"}


def tile_origin(e, n):
    # Atlas's 12 km blocks use the local grid phase (4,000 E / 7,800 N).
    return int(4000 + math.floor((e-4000) / 12000) * 12000), int(7800 + math.floor((n-7800) / 12000) * 12000)


def get_osm_named(region, pbf_root):
    """Return named OSM points/ways without copying any image or text content."""
    if osmium is None:
        return []
    path = pbf_root / f"{region}.osm.pbf"
    if not path.is_file():
        return []
    target = OSM_NAMES.get(region, set())
    out = []
    proc = osmium.FileProcessor(str(path), thread_pool=osmium.io.ThreadPool(2)).with_locations("flex_mem")
    for obj in proc:
        name = obj.tags.get("name")
        if name not in target:
            continue
        tags = {k:obj.tags.get(k) for k in ("natural", "place", "tourism", "wikidata", "wikipedia") if obj.tags.get(k)}
        if obj.is_node():
            if not obj.location.valid():
                continue
            e, n = TRANSFORM.transform(obj.location.lon, obj.location.lat)
            geom = Point(e, n)
            typ = "osm_named_node"
        elif obj.is_way():
            coords = [(TRANSFORM.transform(node.lon, node.lat)) for node in obj.nodes if node.location.valid()]
            if len(coords) < 2:
                continue
            if len(coords) >= 4 and coords[0] == coords[-1]:
                geom = sh.Polygon(coords)
                if not geom.is_valid: geom = geom.buffer(0)
            else:
                geom = LineString(coords)
            typ = "osm_named_way"
        else:
            continue
        out.append((region, int(obj.id), name, typ, tags, geom))
    return out


def collect_vector(sites):
    sys.path.insert(0, str(ATLAS))
    from bake.maps import read
    records = []
    seen = set()
    for site in sites:
        e0, n0 = tile_origin(site["e"], site["n"])
        tile_dirs = [(e0, n0)]
        # Site crops can straddle an Atlas 12 km tile edge.
        r = site["radius"]
        for e in (site["e"]-r, site["e"]+r):
            for n in (site["n"]-r, site["n"]+r):
                tile = tile_origin(e,n)
                if tile not in tile_dirs:
                    tile_dirs.append(tile)
        crop = box(site["e"]-r,site["n"]-r,site["e"]+r,site["n"]+r)
        for e,n in tile_dirs:
            db,_ = read(LAYERS,e,n)
            for k in KIND:
                if k not in db: continue
                geoms, ids, flags, widths = db[k]
                for geom, ident in zip(geoms,ids):
                    ident = int(ident)
                    key=(k,ident,site["key"])
                    if key in seen or not geom.intersects(crop): continue
                    clipped = geom.intersection(crop)
                    if clipped.is_empty or clipped.length < .05 and clipped.area < .05: continue
                    seen.add(key)
                    records.append({"geometry":clipped,"source":"OSM" if k in (27,46,49) else "OS OpenMap Local","layer":KIND[k],"source_id":ident,"site_key":site["key"],"feature_code":k,"flags":int(flags[np.where(ids==ident)[0][0]]) if len(ids) else 0})
    return records


def sample_raster_pair(dtm, dsm, e, n):
    """Read the nearest 1 m cell centre at an EPSG:27700 coordinate."""
    def one(src):
        row, col = src.index(float(e), float(n))
        z = src.read(1, window=((row,row+1),(col,col+1)), boundless=True)[0,0]
        if z == src.nodata or z < -1000000: return None
        return float(z)/1000.
    return one(dtm), one(dsm)


def find_durdle_gap(vector):
    left = next((r["geometry"] for r in vector if r["feature_code"]==27 and r["source_id"]==260821348),None)
    right = next((r["geometry"] for r in vector if r["feature_code"]==27 and r["source_id"]==260821349),None)
    # This returns a segment split for audit only.  The full way 260821347
    # bridges it, so the result is never an aperture measurement.
    if left is None or right is None: return None
    a = np.asarray(left.coords)
    b = np.asarray(right.coords)
    pairs = [(np.linalg.norm(x-y),x,y) for x in (a[0],a[-1]) for y in (b[0],b[-1])]
    d, p, q = min(pairs,key=lambda item:item[0])
    return {"end_a":[float(p[0]),float(p[1])],"end_b":[float(q[0]),float(q[1])],"span_m":float(d),"midpoint":[float((p[0]+q[0])/2),float((p[1]+q[1])/2)],"bearing_deg_from_east":float(math.degrees(math.atan2(q[1]-p[1],q[0]-p[0])))}


def write_vectors(records, path):
    import pyogrio.raw
    fields=["source","layer","source_id","site_key","feature_code","flags"]
    columns=[np.asarray([r[k] for r in records],dtype=object if k in ("source","layer","site_key") else "i8") for k in fields]
    geoms=np.asarray(sh.to_wkb([r["geometry"] for r in records]),dtype=object)
    pyogrio.raw.write(path,geoms,columns,fields,layer="mapped_coast_evidence",driver="GPKG",geometry_type="Unknown",crs="EPSG:27700")


def make_durdle_plots(vector, named, out):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    from matplotlib.patches import FancyArrowPatch
    x0,x1,y0,y1=380450,380760,80155,80315
    with rasterio.open(RASTER_DTM) as d, rasterio.open(RASTER_DSM) as s:
        win=d.window(x0,y0,x1,y1).round_offsets().round_lengths()
        win_s=s.window(x0,y0,x1,y1).round_offsets().round_lengths()
        # Rasterio window expects left,bottom,right,top through window().
        a=d.read(1,window=win).astype("f4")/1000.
        b=s.read(1,window=win_s).astype("f4")/1000.
        a[a < -1000000]=np.nan;b[b < -1000000]=np.nan
        left=float(d.window_transform(win).c);top=float(d.window_transform(win).f)
    extent=(left,left+a.shape[1],top-a.shape[0],top)
    fig,axs=plt.subplots(1,2,figsize=(14,7),constrained_layout=True)
    for ax,z,title in zip(axs,(a,b),("CEH 1 m DTM, m ODN","CEH 1 m DSM, m ODN")):
        im=ax.imshow(z,extent=extent,origin="upper",cmap="terrain",vmin=-2,vmax=45,interpolation="nearest")
        ax.set_title(title);ax.set_xlabel("BNG E (m)");ax.set_ylabel("BNG N (m)");ax.set_aspect("equal")
        for f in vector:
            if f["site_key"]!="durdle_door":continue
            g=f["geometry"]
            if f["feature_code"]==27:
                parts=[g] if g.geom_type=="LineString" else list(getattr(g,"geoms",[]))
                for part in parts:
                    xy=np.asarray(part.coords);ax.plot(xy[:,0],xy[:,1],color="#141414",lw=1.15)
            elif f["feature_code"]==49:
                parts=[g] if g.geom_type=="Polygon" else list(getattr(g,"geoms",[]))
                for part in parts:
                    if part.geom_type=="Polygon":
                        x,y=part.exterior.xy;ax.plot(x,y,color="#df8935",lw=.65)
            elif f["feature_code"]==79:
                parts=[g] if g.geom_type=="Polygon" else list(getattr(g,"geoms",[]))
                for part in parts:
                    if part.geom_type=="Polygon":
                        x,y=part.exterior.xy;ax.plot(x,y,color="#75d4d0",lw=.55)
        gap=find_durdle_gap(vector)
        if gap:
            p=np.array(gap["end_a"]);q=np.array(gap["end_b"]);c=np.array(gap["midpoint"])
            ax.scatter([p[0],q[0]],[p[1],q[1]],s=18,c="#d62728",zorder=5)
            ax.annotate("split endpoints: %.1f m\nconnected by way 260821347"%gap["span_m"],xy=c,xytext=(c[0]+24,c[1]+30),color="#8b1a1a",fontsize=8,arrowprops={"arrowstyle":"->","color":"#8b1a1a"})
        ax.scatter([380506.81],[80201.58],marker="x",s=42,c="white",lw=1.4,label="OSM Durdle Door arch marker")
        ax.set_xlim(x0,x1);ax.set_ylim(y0,y1)
        ax.legend(loc="lower left",fontsize=8,framealpha=.85)
    fig.colorbar(im,ax=axs,shrink=.77,label="m ODN")
    fig.suptitle("Durdle Door — mapped geometry against paired 1 m surface data",fontsize=15)
    fig.savefig(out/"durdle-plan.png",dpi=180);plt.close(fig)

    # A wider context plan gives the coast and neighbouring Durdle/Man o' War
    # geometry room while keeping the detailed arch evidence above readable.
    cx0,cx1,cy0,cy1=379750,381100,80050,80650
    with rasterio.open(RASTER_DTM) as d:
        win=d.window(cx0,cy0,cx1,cy1).round_offsets().round_lengths()
        z=d.read(1,window=win).astype("f4")/1000.;z[z < -1000000]=np.nan
        tr=d.window_transform(win);ext=(tr.c,tr.c+win.width,tr.f-win.height,tr.f)
    fig,ax=plt.subplots(figsize=(9,6),constrained_layout=True)
    ax.imshow(z,extent=ext,origin="upper",cmap="terrain",vmin=-2,vmax=45,interpolation="nearest")
    for f in vector:
        if f["site_key"] not in ("durdle_door","man_o_war_cove","bats_head","stair_hole"):continue
        g=f["geometry"]
        parts=[g] if g.geom_type in ("LineString","Polygon") else list(getattr(g,"geoms",[]))
        for part in parts:
            if part.geom_type=="LineString" and f["feature_code"]==27:
                xy=np.asarray(part.coords);ax.plot(xy[:,0],xy[:,1],color="#161616",lw=.75)
            elif part.geom_type=="Polygon" and f["feature_code"] in (49,79):
                x,y=part.exterior.xy;ax.plot(x,y,color="#d88734" if f["feature_code"]==49 else "#62cecb",lw=.45)
    ax.scatter([380506.81,380768.12],[80201.58,80229.63],c=["white","#ffdf55"],edgecolors="#222",s=32,zorder=4)
    ax.text(380506.81,80201.58,"Durdle Door node",color="white",fontsize=8,ha="right",va="bottom",path_effects=[])
    ax.text(380768.12,80229.63,"Man o' War Cove",color="black",fontsize=8,ha="left",va="bottom")
    gap=find_durdle_gap(vector)
    if gap:
        q=np.array(gap["midpoint"]);ax.scatter([q[0]],[q[1]],marker="+",c="#f00",s=48,zorder=5)
        ax.annotate("split endpoints connected by OSM way 260821347",xy=q,xytext=(q[0]-100,q[1]+110),fontsize=8,color="#8b1a1a",arrowprops={"arrowstyle":"->","color":"#8b1a1a"})
    ax.set(xlim=(cx0,cx1),ylim=(cy0,cy1),xlabel="BNG E (m)",ylabel="BNG N (m)",title="Durdle Door, Man o' War Cove and adjacent mapped coastal evidence")
    ax.set_aspect("equal");fig.savefig(out/"durdle-context.png",dpi=160);plt.close(fig)

    gap=find_durdle_gap(vector)
    if not gap:return
    cx,cy=gap["midpoint"]
    xgrid=np.arange(cx-80,cx+81,1,dtype="f8")
    ygrid=np.arange(cy-80,cy+81,1,dtype="f8")
    with rasterio.open(RASTER_DTM) as d,rasterio.open(RASTER_DSM) as s:
        profiles=[]
        for axis,offs,coords in [("E-W",xgrid,np.column_stack([xgrid,np.full_like(xgrid,cy)])),("N-S",ygrid,np.column_stack([np.full_like(ygrid,cx),ygrid]))]:
            dt=np.array([sample_raster_pair(d,s,x,y) for x,y in coords],dtype=object)
            for (x,y),(z1,z2) in zip(coords,dt):profiles.append((axis,x,y,z1,z2))
    with (out/"durdle-sections.csv").open("w",newline="") as f:
        w=csv.writer(f);w.writerow(["section","e_bng_m","n_bng_m","dtm_m_odn","dsm_m_odn"]);w.writerows(profiles)
    fig,axs=plt.subplots(2,1,figsize=(12,8),constrained_layout=True)
    for ax,axis,coords,key in [(axs[0],"E-W",xgrid,"e_bng_m"),(axs[1],"N-S",ygrid,"n_bng_m")]:
        rows=[row for row in profiles if row[0]==axis]
        u=[row[1] if axis=="E-W" else row[2] for row in rows]
        ax.plot(u,[row[3] if row[3] is not None else np.nan for row in rows],label="DTM ground",lw=1.4)
        ax.plot(u,[row[4] if row[4] is not None else np.nan for row in rows],label="DSM surface",lw=.85,alpha=.8)
        ax.set_ylabel("m ODN");ax.grid(alpha=.25);ax.set_xlabel(key.replace("_"," "))
        ax.axvline(cx if axis=="E-W" else cy,color="#b2182b",ls="--",lw=.8)
        ax.set_title(f"{axis} profile through mapped cliff trace split, centre BNG ({cx:.1f}, {cy:.1f})")
    axs[0].legend();fig.suptitle("CEH 1 m cells: profiles show mapped surface elevations, not arch underside clearance")
    fig.savefig(out/"durdle-sections.png",dpi=180);plt.close(fig)


def make_feature_plan(vector,named,keys,extent,title,path):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    fig,ax=plt.subplots(figsize=(9,7),constrained_layout=True)
    colors={27:("#1a1a1a","OSM cliff"),49:("#d98938","OSM exposed surface"),78:("#5ca5dc","OS tidal water"),79:("#45c9c0","OS foreshore"),46:("#3e8dd1","OSM water")}
    used=set()
    for f in vector:
        if f["site_key"] not in keys:continue
        g=f["geometry"];code=f["feature_code"]
        # Tidal-water polygons include broad tile/sea borders; those edges are
        # not shoreline evidence and would make the small diagrams misleading.
        if code==78:continue
        col,label=colors[code]
        parts=[g] if g.geom_type in ("LineString","Polygon") else list(getattr(g,"geoms",[]))
        for part in parts:
            if part.geom_type=="LineString":
                xy=np.asarray(part.coords);ax.plot(xy[:,0],xy[:,1],color=col,lw=1.0 if code==27 else .65)
            elif part.geom_type=="Polygon":
                x,y=part.exterior.xy;ax.plot(x,y,color=col,lw=.55)
        used.add(code)
    for region,ident,name,typ,tags,g in named:
        if g.bounds[2]<extent[0] or g.bounds[0]>extent[1] or g.bounds[3]<extent[2] or g.bounds[1]>extent[3]:continue
        if g.geom_type=="Point":
            ax.scatter([g.x],[g.y],s=30,c="#b2182b",marker="x",linewidths=1.5,zorder=5)
            ax.annotate(name,(g.x,g.y),xytext=(4,4),textcoords="offset points",fontsize=8,color="#8d1121")
        elif g.geom_type=="LineString":
            xy=np.asarray(g.coords);ax.plot(xy[:,0],xy[:,1],color="#c1121f",lw=1.8,label=name)
            mid=g.interpolate(.5,normalized=True);ax.annotate(name,(mid.x,mid.y),xytext=(4,3),textcoords="offset points",fontsize=8,color="#8d1121")
        elif g.geom_type=="Polygon":
            x,y=g.exterior.xy;ax.plot(x,y,color="#c1121f",lw=1.25)
            mid=g.representative_point();ax.annotate(name,(mid.x,mid.y),xytext=(4,3),textcoords="offset points",fontsize=8,color="#8d1121")
    if "pinnacles" in keys:
        site=next(s for s in SITES if s["key"]=="pinnacles")
        ax.scatter([site["e"]],[site["n"]],s=35,facecolors="none",edgecolors="#6a3d9a",marker="o",zorder=6)
        ax.annotate("Pinnacle area (approx. only)",(site["e"],site["n"]),xytext=(4,4),textcoords="offset points",fontsize=8,color="#6a3d9a")
    for code,(color,label) in colors.items():
        if code in used:ax.plot([],[],color=color,label=label,lw=1.2)
    ax.set(xlim=(extent[0],extent[1]),ylim=(extent[2],extent[3]),xlabel="BNG E (m)",ylabel="BNG N (m)",title=title)
    ax.set_aspect("equal");ax.grid(alpha=.18);ax.legend(loc="best",fontsize=8,framealpha=.9)
    fig.savefig(path,dpi=160);plt.close(fig)


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--no-named-pbf",action="store_true",help="skip reading regional PBFs and export only Atlas tile geometry")
    args=p.parse_args()
    OUT.mkdir(parents=True,exist_ok=True)
    vector=collect_vector(SITES)
    write_vectors(vector,OUT/"coast-evidence.gpkg")
    named=[]
    if not args.no_named_pbf:
        pbfroot=CACHE_ROOT/"vector"
        for region in ("dorset","isle-of-wight","wales"):
            named.extend(get_osm_named(region,pbfroot))
    # Correct the Stair Hole anchor from its source node by explicit lookup.
    site_by_id={site["anchor_id"]:site for site in SITES if site["anchor_id"]}
    for region,ident,name,typ,tags,geom in named:
        site=site_by_id.get(ident)
        if site:
            site["e"],site["n"]=geom.x,geom.y
    named_records=[{"geometry":g,"source":"OpenStreetMap","layer":typ,"source_id":ident,"name":name,"tags":json.dumps(tags,ensure_ascii=False),"region":region} for region,ident,name,typ,tags,g in named]
    if named_records:
        # Separate layer avoids flattening named source geometry into the base layer schema.
        import pyogrio.raw
        fields=["source","layer","source_id","name","tags","region"]
        columns=[np.asarray([r[k] for r in named_records],dtype=object if k in ("source","layer","name","tags","region") else "i8") for k in fields]
        geoms=np.asarray(sh.to_wkb([r["geometry"] for r in named_records]),dtype=object)
        pyogrio.raw.write(OUT/"named-osm.gpkg",geoms,columns,fields,layer="named_osm_features",driver="GPKG",geometry_type="Unknown",crs="EPSG:27700")
    gap=find_durdle_gap(vector)
    marker=(380506.81237125525,80201.58465115854)
    measurements={"durdle_split_in_cliff_way_traces":gap,"arch_marker_bng_m":[float(marker[0]),float(marker[1])],"marker_to_trace_midpoint_m":float(math.dist(marker,gap["midpoint"])) if gap else None,"continuous_trace_mid_node_bng_m":[380594.51,80193.86],"interpretation":"The 27.2 m endpoint separation is only a split between OSM ways 260821348 and 260821349. A third natural=cliff way 260821347 continues through the interval, with an intermediate node near the midpoint. This is not an independently mapped aperture and must not be treated as the arch clear span.","source_ids":{"split_trace_a":260821348,"split_trace_b":260821349,"continuous_trace":260821347,"arch_marker_node":211011706},"vertical_clearance_m":None,"clearance_reason":"The paired CEH DTM/DSM provide surface elevations only and the local samples do not expose the underside of the rock arch."}
    rock_footprints=[]
    footprint_anchors={521643932:(marker,211011706,"Durdle Door"),521643934:(marker,211011706,"Durdle Door"),1060589400:((405513.3338608571,82528.65702211385),14383131,"Old Harry Rocks"),29200057:((384373.6587619839,79791.48680124822),4478900294,"Mupe Bay")}
    for ident in (521643932,521643934,1060589400,29200057):
        found=next((r["geometry"] for r in vector if r["feature_code"]==49 and r["source_id"]==ident),None)
        if found is None:continue
        parts=list(found.geoms) if found.geom_type=="MultiPolygon" else [found]
        env=sh.oriented_envelope(found)
        ring=np.asarray(env.exterior.coords)[:4]
        sides=[float(np.linalg.norm(ring[(i+1)%4]-ring[i])) for i in range(4)]
        anchor,anchor_id,anchor_name=footprint_anchors[ident]
        rock_footprints.append({"osm_area_id":ident,"classification":"natural=bare_rock","nearby_anchor":anchor_name,"anchor_node_id":anchor_id,"anchor_bng_m":[float(anchor[0]),float(anchor[1])],"area_m2":float(found.area),"bounds_bng_m":[float(x) for x in found.bounds],"oriented_envelope_side_lengths_m":sides,"polygon_holes":int(sum(len(part.interiors) for part in parts)),"contains_anchor_node":bool(found.contains(Point(*anchor))),"anchor_to_boundary_m":float(Point(*anchor).distance(found.boundary)) if found.contains(Point(*anchor)) else None})
    measurements["durdle_bare_rock_footprints"]=[x for x in rock_footprints if x["osm_area_id"] in (521643932,521643934)]
    measurements["other_rock_surface_footprints"]=[x for x in rock_footprints if x["osm_area_id"] in (1060589400,29200057)]
    rock_surface=[]
    with rasterio.open(RASTER_DTM) as d,rasterio.open(RASTER_DSM) as s:
        from rasterio.features import geometry_mask
        for ident in (521643932,521643934,1060589400,29200057):
            found=next((r["geometry"] for r in vector if r["feature_code"]==49 and r["source_id"]==ident),None)
            if found is None:continue
            dw=d.window(*found.bounds).round_offsets().round_lengths();sw=s.window(*found.bounds).round_offsets().round_lengths()
            a=d.read(1,window=dw);b=s.read(1,window=sw)
            inside=geometry_mask([mapping(found)],out_shape=a.shape,transform=d.window_transform(dw),invert=True)
            va=inside&(a!=d.nodata)&(a>-1000000);vb=inside&(b!=s.nodata)&(b>-1000000)
            item={"osm_area_id":ident,"inside_cells":int(inside.sum()),"dtm_valid_cells":int(va.sum()),"dsm_valid_cells":int(vb.sum()),"dtm_valid_fraction":float(va.sum()/max(1,inside.sum())),"dsm_valid_fraction":float(vb.sum()/max(1,inside.sum()))}
            if va.any():
                vals=a[va].astype("f8")/1000.;ii=np.argmax(np.where(va,a,-2147483648));rr,cc=np.unravel_index(ii,a.shape);tr=d.window_transform(dw)
                item.update({"dtm_min_m_odn":float(vals.min()),"dtm_median_m_odn":float(np.median(vals)),"dtm_max_m_odn":float(vals.max()),"dtm_max_bng_m":[float(tr.c+cc*tr.a+.5*tr.a),float(tr.f+rr*tr.e+.5*abs(tr.e))]})
            if vb.any():
                vals=b[vb].astype("f8")/1000.;item.update({"dsm_min_m_odn":float(vals.min()),"dsm_median_m_odn":float(np.median(vals)),"dsm_max_m_odn":float(vals.max())})
            rock_surface.append(item)
    measurements["durdle_bare_rock_surface_samples"]=[x for x in rock_surface if x["osm_area_id"] in (521643932,521643934)]
    measurements["other_rock_surface_samples"]=[x for x in rock_surface if x["osm_area_id"] in (1060589400,29200057)]
    # Paired source extent and local spot statistics are recorded separately.
    if gap:
        cx,cy=gap["midpoint"]
        with rasterio.open(RASTER_DTM) as d,rasterio.open(RASTER_DSM) as s:
            measured=[]
            for dy in (-8,-4,0,4,8):
                for dx in range(-16,17,4):
                    z1,z2=sample_raster_pair(d,s,cx+dx,cy+dy)
                    if z1 is not None:measured.append((dx,dy,z1,z2))
            if measured:
                measurements["dtm_dsm_spot_window"]={"offset_extent_m":[-16,16,-8,8],"valid_cells":len(measured),"min_dtm_m_odn":min(x[2] for x in measured),"max_dtm_m_odn":max(x[2] for x in measured),"min_dsm_m_odn":min(x[3] for x in measured),"max_dsm_m_odn":max(x[3] for x in measured),"meaning":"surface samples only; no under-arch visibility claim"}
            marks={"OSM arch marker":(380506.81237125525,80201.58465115854),"split endpoint A":tuple(gap["end_a"]),"split midpoint":tuple(gap["midpoint"]),"split endpoint B":tuple(gap["end_b"])}
            measurements["durdle_spot_heights_m_odn"]={name:{"bng":[e,n],"dtm":sample_raster_pair(d,s,e,n)[0],"dsm":sample_raster_pair(d,s,e,n)[1]} for name,(e,n) in marks.items()}
    site_surfaces=[]
    with rasterio.open(RASTER_DTM) as d,rasterio.open(RASTER_DSM) as s:
        for site in SITES:
            e,n,r=site["e"],site["n"],site["radius"]
            win=d.window(e-r,n-r,e+r,n+r).round_offsets().round_lengths()
            win_s=s.window(e-r,n-r,e+r,n+r).round_offsets().round_lengths()
            a=d.read(1,window=win);b=s.read(1,window=win_s)
            va=(a!=d.nodata)&(a>-1000000);vb=(b!=s.nodata)&(b>-1000000);paired=va&vb
            result={"site_key":site["key"],"window_bng":[e-r,n-r,e+r,n+r],"window_cells":int(a.size),"dtm_valid_fraction":float(va.mean()),"dsm_valid_fraction":float(vb.mean()),"paired_valid_fraction":float(paired.mean())}
            if va.any():
                values=a[va].astype("f8")/1000.;idx=np.argmax(np.where(va,a,-2147483648));rr,cc=np.unravel_index(idx,a.shape);tr=d.window_transform(win)
                result.update({"dtm_min_m_odn":float(values.min()),"dtm_max_m_odn":float(values.max()),"dtm_max_cell_bng":[float(tr.c+cc*tr.a+.5*tr.a),float(tr.f+rr*tr.e+.5*abs(tr.e))]})
            if vb.any():
                values=b[vb].astype("f8")/1000.;result.update({"dsm_min_m_odn":float(values.min()),"dsm_max_m_odn":float(values.max())})
            site_surfaces.append(result)
    # JSON copies of named anchors and curated provenance are intentionally small.
    catalogue={"crs":"EPSG:27700","sources":{"OSM":"Local regional PBF extract; source geometries/IDs and selected tags retained in named_osm_features. ODbL 1.0.","OS_OpenMap_Local":"Atlas layer codes 78 TidalWater and 79 Foreshore; Crown copyright/database rights, OS Open Government Licence v3.","CEH":"CEH 1 m merged DTM/DSM; derived profiles and plan only; OGL v3."},"sites":[{k:v for k,v in s.items() if k!="radius"} for s in SITES],"named_osm_features":[{"region":r,"osm_id":i,"name":n,"type":t,"tags":tags,"bng":[float(g.x),float(g.y)] if g.geom_type=="Point" else None,"bounds":[float(v) for v in g.bounds]} for r,i,n,t,tags,g in named],"surface_audit":site_surfaces,"measurements":measurements}
    (OUT/"catalogue.json").write_text(json.dumps(catalogue,indent=2,ensure_ascii=False)+"\n")
    make_durdle_plots(vector,named,OUT)
    make_feature_plan(vector,named,{"old_harry","pinnacles"},(404600,406100,81500,83050),"Old Harry and Pinnacle area — mapped geometry / BNG metres",OUT/"purbeck-stacks.png")
    make_feature_plan(vector,named,{"freshwater_bay"},(434450,435150,85450,85720),"Freshwater Bay — Mermaid Rock and Stag Rock coastline records",OUT/"freshwater-rocks.png")
    make_feature_plan(vector,named,{"st_catherines"},(448900,450200,75000,76200),"St Catherine's Point — local mapped cliff and foreshore evidence",OUT/"st-catherines.png")
    make_feature_plan(vector,named,{"nefyn"},(229000,232600,338800,342300),"Nefyn / Porth Dinllaen — rocky headland context, no named stack geometry",OUT/"nefyn-coast.png")
    print(json.dumps({"vector_features":len(vector),"named_features":len(named),"durdle_candidate_gap_m":None if not gap else round(gap["span_m"],2),"output":str(OUT)},indent=2))

if __name__=="__main__":main()
