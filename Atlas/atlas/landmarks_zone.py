"""Prioritise exposed headlands, long piers and recognisable village centres.
Supplement the flight-density and ridge footprint. The combined request is
estimated against the original byte directory before use.
"""
from zone import *
import sqlite3
from collections import Counter
def extra_pairs():
    p=[(shape(i['geometry']),i['properties']['priority'])for i in json.loads((priority/'phase3.geojson').read_text())['features']]
    area=country(border,'England').simplify(140,preserve_topology=False).buffer(1800,quad_segs=2)
    sh.prepare(area)
    coastal=sqlite3.connect((src/'monuments/maritime/maritime.sqlite3').resolve().as_uri()+'?mode=ro&immutable=1',uri=True)
    civic=sqlite3.connect((src/'monuments/greens/greens.sqlite3').resolve().as_uri()+'?mode=ro&immutable=1',uri=True)
    with np.load(priority/'interest.npz')as measures:
        f={k:measures[k]for k in ('low','high','traffic','near','edge')}
    count=Counter()
    for x,y,k,g in coastal.execute("""select easting,northing,kind,geometry from feature
                where status!='inactive' and alias_of is null and (
                (kind='pier' and geometry_length_m>95 and geometry_role='area') or
                (kind='pier' and geometry_length_m>204 and geometry_role='axis') or
                (kind='marina' and priority>=3 and geometry_role='area'))"""):
        if not sh.contains_xy(area,x,y):continue
        poly=sh.from_wkb(g)
        if poly.area>2.5e6:continue
        p.append((poly.buffer(185,quad_segs=2).simplify(68),6));count[k]+=1
    for x,y,k in civic.execute("""select anchor_e,anchor_n,kind from feature where
                kind in ('public_square','village_green','market_cross','clock_tower','churchyard','lychgate','bandstand')
                and area_peer_uid is null"""):
        if not sh.contains_xy(area,x,y):continue
        i,j=int((x-64000)//600),int((y+4200)//600)
        if i<0 or i>=1080 or j<0 or j>=1700:continue
        low,high,passes,near,edge=[float(f[n][j,i])for n in ('low','high','traffic','near','edge')]
        score=max(low,high*.82,min(.87,passes/36.),.9-max(0,near-3)*.052,.92-max(0,edge-3)*.06)
        if k=='churchyard' and score<.516:continue
        if k not in ('market_cross','clock_tower','lychgate')and score<.363:continue
        p.append((sh.Point(x,y).buffer(148 if k=='churchyard'else 225,quad_segs=2),4));count[k]+=1
    print(count)
    return p

if __name__=='__main__':
    j=extra_pairs()
    expected=estimate(j,True)
    if expected<55.7e9:output(priority/'phase3plus.geojson',j)

