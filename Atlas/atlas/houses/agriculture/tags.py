"""Controlled OSM agricultural classification and compact physical attributes."""
import re

BUILDINGS={'barn','farm_auxiliary','stable','cowshed','sty','pigsty','poultry_house','farm','greenhouse','slurry_tank','silo','farmhouse','oast_house','livestock','sheepfold','cattle_shed'}
INSTALL_TAGS={('man_made','silo'),('man_made','storage_tank'),('man_made','slurry_tank'),('man_made','bunker_silo'),('landuse','farmyard'),('landuse','greenhouse_horticulture'),('amenity','slurry_tank'),('product','silage')}
def classify(t, area=False):
    lu=t.get('landuse'); b=t.get('building'); typ=t.get('building:use') or t.get('building:agricultural')
    if area and lu=='farmyard': return 'farmyard','farmyard'
    if area and lu=='farmland': return 'farmland','farmland'
    if area and lu=='vineyard': return 'vineyard','vineyard'
    if b and b not in {'no','yes'} and b in BUILDINGS: return 'building',b
    if b=='yes' and typ in BUILDINGS: return 'building',typ
    if (t.get('man_made'),t.get('product')) in {('silo','silage'),('storage_tank','slurry'),('storage_tank','manure')}:
        return 'installation',f"{t.get('man_made')}_{t.get('product')}"
    for key,value in INSTALL_TAGS:
        if t.get(key)==value and (area or key in {'man_made','amenity'}): return 'installation',f'{key}_{value}'
    if area and t.get('landuse')=='greenhouse_horticulture': return 'installation','greenhouse_horticulture'
    return None

def number(v):
    m=re.fullmatch(r'\s*(\d+(?:\.\d+)?)\s*(?:m|metres?)?\s*',v or '',re.I)
    return float(m.group(1)) if m else None

def attributes(t):
    out={}
    for key,dest in [('height','height_m'),('building:levels','storeys'),('roof:height','roof_height_m')]:
        n=number(t.get(key))
        if n is not None and 0<n<200: out[dest]=round(n,2) if dest.endswith('_m') else int(n) if n.is_integer() else None
    for key in ('roof:shape','roof:material','roof:colour','building:material','building:colour','building:facade:material','building:facade:colour','building:condition','building:use'):
        v=t.get(key)
        if v and len(v)<48 and re.fullmatch(r'[A-Za-z0-9_:# -]+',v): out[key.replace(':','_')]=v.lower()
    return out
