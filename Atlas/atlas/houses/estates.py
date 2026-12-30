"""Use mapped building functions to protect the shape of a single hall.

An address pin or a home business never decides this. Only compare
untyped footprints. A school boundary may cover both teaching blocks
and houses, so broad sites require more evidence than a matched building.
"""
import numpy as np,shapely as sh
from . import employment
STRONG=('os_important_building','building_type')
CIVIC={'school','university','college','healthcare','care_home','hospital','civic_office','community_hall','public_building'}
HALL={'warehouse','industrial'}

def compare(g,records):
    """For each candidate return exact use, site and near-workshop cue."""
    result=np.zeros(len(g),'u1');campus=np.zeros(len(g),bool);near=np.zeros(len(g),bool)
    hits=[v for v in records if v['evidence']!='business_point' and v['geometry'].area>=21]
    if not hits or not len(g):return result,campus,near
    sites=np.array([v['geometry']for v in hits],object)
    bad=~sh.is_valid(sites)
    if bad.any():sites[bad]=sh.buffer(sites[bad],0.)
    tree=sh.STRtree(sites)
    i,j=tree.query(g,predicate='dwithin',distance=16.)
    if not len(i):return result,campus,near
    industrial=np.array([q['category']in HALL and q['evidence']in STRONG for q in hits])
    near[i[industrial[j]]]=True
    cut=sh.intersects(g[i],sites[j]);i=i[cut];j=j[cut]
    if not len(i):return result,campus,near
    # A building with almost the same shape can confirm a use even if the
    # surrounding contextual polygon is residential. A site cannot.
    extent=sh.area(sh.intersection(g[i],sites[j]))
    fit=extent/np.maximum(1,sh.area(g)[i]);part=extent/np.maximum(1,sh.area(sites)[j])
    for n in np.argsort(fit+part):
        if fit[n]<.706:continue
        k=i[n];rec=hits[j[n]];category=rec['category']
        if rec['evidence']in STRONG and part[n]>.37:
            if category in HALL:result[k]=15
            elif category=='office':result[k]=16
            elif category in CIVIC:result[k]=17
        elif category in CIVIC and fit[n]>.90:campus[k]=True
    return result,campus,near

def context(x,y,g):
    return compare(g,employment.read(x-372,y-372,x+12372,y+12372,
             evidence=(*STRONG,'os_functional_site','explicit_site')))

def broad(code,premises,length,width,area,lo,mid,hi,levels,campus,nearby):
    """No specific mapped use. Look for a continuous measured deck or
    a deep wing in a positive, non-residential institutional boundary."""
    if code==255:return 0
    avg=area/max(1.,length)
    if campus and code!=11 and (area>=477 and width>=13.65 and avg>=10.75 or
        area>=245 and avg>=9.4 and 3.2<=mid<=13 and hi-lo<=1.57):return 17
    if premises<3 or levels>2 or not 3.62<=mid<=8.2 or lo<3 or hi-lo>.99:return 0
    if code==11:
        if levels<=1 and avg>=9.67 and area>=304 and length>=23.7:return 11
        return 0
    if code not in (0,16):return 0
    if nearby and length>=28 and area>=365 and avg>=10.45 and levels<2:return 15
    if length>=41 and avg>=12.26 and area>=628 and premises>=4:
        # No specific site type. Keep an office frontage, without
        # industrial doors, on an anonymous two-storey roof.
        return 16 if levels>=2 or code==16 or mid>6.85 else 15
    return 0
