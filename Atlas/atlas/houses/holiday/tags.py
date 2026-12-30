"""Allowlisted OSM tags for holiday structures, parks and pitches."""
import re

STRUCTURES={'chalet','beach_hut','static_caravan','mobile_home','cabin'}
def classify(t,area):
    b=t.get('building')
    if b in STRUCTURES: return 'structure',b
    # Explicit tourism=chalet is a mapped accommodation feature; retain area geometry
    # only so a generic POI node cannot masquerade as a roof footprint.
    if area and t.get('tourism')=='chalet': return 'structure','chalet'
    if t.get('tourism') in {'caravan_site','camp_site','holiday_park'}:
        v=t['tourism']; return 'park',{'caravan_site':'caravan_site','camp_site':'camp_site','holiday_park':'holiday_park'}[v]
    if t.get('landuse')=='caravan_site': return 'park','caravan_site'
    if t.get('tourism')=='camp_pitch' or t.get('camp_site')=='camp_pitch' or t.get('caravan_site')=='camp_pitch':
        return 'pitch','camp_pitch'
    return None

def attributes(t):
    out={}
    for key,dest in [('tents','tent_capacity'),('caravans','caravan_capacity'),('static_caravans','static_caravan_capacity'),('mobile_homes','mobile_home_capacity')]:
        v=t.get(key,'')
        if re.fullmatch(r'\d{1,5}',v): out[dest]=int(v)
    for key,dest in [('camp_site','camp_site_type'),('caravan_site','caravan_site_type')]:
        v=t.get(key)
        if key in t and v and v!='camp_pitch' and re.fullmatch(r'[A-Za-z0-9_ -]{1,32}',v): out[dest]=v.lower()
    for key,dest in [('building:levels','storeys'),('height','height_m')]:
        v=t.get(key,''); m=re.fullmatch(r'\s*(\d+(?:\.\d+)?)\s*(?:m)?\s*',v,re.I)
        if m and 0<float(m.group(1))<100: out[dest]=float(m.group(1)) if dest.endswith('_m') else int(float(m.group(1)))
    return out
