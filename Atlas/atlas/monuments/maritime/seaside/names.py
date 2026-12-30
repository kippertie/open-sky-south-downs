"""Identify public decks by their mapped ways. Do not infer a pier's
identity from a harbour cluster or from the length of a floating pier."""
from pathlib import Path
import os,osmium
from .profile import keymap
from .. import connect,get_feature
def main():
    db=connect();lookup=keymap()
    for label in 'isle-of-wight hampshire west-sussex east-sussex dorset essex norfolk lancashire north-yorkshire wales'.split():
        p=Path(os.environ['XC_CACHE'])/'vector'/(label+'.osm.pbf')
        if not p.is_file():continue
        for o in osmium.FileProcessor(p,osmium.osm.WAY).with_filter(osmium.filter.TagFilter(('man_made','pier'),('man_made','jetty'))):
            uid='w'+str(o.id)
            name=o.tags.get('name','')
            if uid not in lookup and ('pier' not in name.lower()or not name):continue
            r=get_feature(db,uid)
            if r is None:print(label,uid,name,'absent');continue
            if (r['geometry_length_m'] or 0)<85 and uid not in lookup:continue
            print(label,uid,lookup.get(uid,'-'),name or 'unnamed',round(r['easting'],1),round(r['northing'],1),round(r['geometry_length_m']or 0,1),round(r['geometry_width_m']or 0,1),round(r['wet_fraction']or 0,3),r['status'])
    db.close()
if __name__=='__main__':main()
