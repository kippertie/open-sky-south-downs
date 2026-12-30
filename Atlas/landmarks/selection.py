"""Small, reproducible OSM selection. Only way geometry and member roles are retained."""
from pathlib import Path
import argparse
import json

# The complete horse shapes here are cut or surfaced area, not their enclosures.
FIGURES = {
    "bedfordshire": {"w108045955": "Whipsnade White Lion"},
    "buckinghamshire": {"w142491668": "Whiteleaf Cross"},
    "kent": {"w1349175338": "Wye Crown"},
    "oxfordshire": {"r1618450": "Uffington White Horse", "w477815889": "Watlington White Mark"},
    "wiltshire": {
        "w162258889": "Westbury White Horse", "w162269887": "Cherhill White Horse",
        "w299385838": "Marlborough White Horse", "w310688673": "Broad Town White Horse",
        "w350109321": "Hackpen White Horse", "r12281489": "Devizes White Horse",
        "r17891223": "Pewsey White Horse", "r17907347": "Alton Barnes White Horse",
        "w664389182": "Nursteed School White Horse", "r13977151": "Lamb Down",
        "r21217400": "Hurdcott map of Australia", "r6283456": "Bulford Kiwi and NZ",
        "r16631518": "Fovant YMCA", "r16631588": "Fovant poppy",
        "r3428467": "Fovant Royal Welsh", "w136177857": "Fovant Australian",
        "w136180039": "Fovant Devonshire", "w136177858": "Fovant Post Office Rifles",
        "w136177859": "Fovant London Rifle Brigade", "w136177861": "Fovant Wiltshire",
        "w136177855": "Fovant Signals", "w136177864": "Fovant London Rifles"
    },
    "dorset": {"w320874580": "Cerne Abbas Giant"},
}

GIANT = [320874580, *range(320874582,320874592),510163718,510163719,510163721,
         674598654,674599164,675453847,678492843,678493241,678493304,678493305,678493306]
WELSH = [255584460,255584461,*range(255584463,255584469),255584740,255584741,255584742]
INITIALS = [422927517,422927518]

# Extant fragments near the Stonehenge and Avebury rings. At Stonehenge
# several ways are the *union* of uprights and surviving lintels seen from
# above. Keep their identities through extraction. Exclude buried Altar Stone.
STONEHENGE = [99207000+i for i in (713,718,720,722,723,724,725,726,727,728,729,730,731,732,733,
                                  734,735,736,738,741,745,747,750,752,754,756,759,761)] + [
    133262440,133262443,*range(227605772,227605777),377365047,377367000,*range(422721464,422721476)]
AVEBURY = [241013671,241014711,241014715,241014717,241014722,241014723,241014724,
           241015378,241015383,241015385,241015387,241015391,241015402,241015405,241015407,
           241016440,241016441,353236772,353236779,353238383,759535632,*range(759536204,759536249),
           241015388,241015390,241015398,241015400,241015404,241016797,353240088]
WALKS = [372234185,372234190,23721310,482827360,482827361,406482592]
ROPES = [1042411198,1042411199,1190054183]
EXTRA = {"dorset": GIANT, "wiltshire": STONEHENGE+AVEBURY+WELSH+INITIALS+WALKS+ROPES+[227357993,377355515]}


def extract(vector):
    import osmium
    ways, relations = {}, {}
    for county, items in FIGURES.items():
        file = str(Path(vector)/(county+'.osm.pbf'))
        rids = {int(k[1:]) for k in items if k.startswith('r')}
        wids = {int(k[1:]) for k in items if k.startswith('w')} | set(EXTRA.get(county, []))
        if county == 'wiltshire':
            rids.add(3431196)  # internal detail of the Royal Welsh badge
        if rids:
            for relation in osmium.FileProcessor(file, osmium.osm.RELATION).with_filter(osmium.filter.IdFilter(rids)):
                members = [(m.ref,m.role) for m in relation.members if m.type=='w']
                relations[relation.id] = members
                wids.update(k for k,_ in members)
        for obj in osmium.FileProcessor(file).with_locations().with_filter(osmium.filter.IdFilter(wids)):
            if obj.is_way():
                ways[obj.id] = [[p.location.x,p.location.y] for p in obj.nodes]
        if wids.difference(ways) or rids.difference(relations):
            raise ValueError(f'{county}: check for stale way or relation IDs '
                             f'{wids.difference(ways)}, {rids.difference(relations)}')
        print(f'{county}: {len(wids)} ways, {len(rids)} relations')
    return {"copyright":"© OpenStreetMap contributors. Extracts via Geofabrik. "
                        "Open Database License (ODbL) 1.0 https://www.openstreetmap.org/copyright",
            "units":"[longitude, latitude] in 10^-7 degrees WGS84",
            "ways":ways, "relations":relations}


if __name__=='__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("vector", type=Path, help="Directory of <county>.osm.pbf files")
    parser.add_argument("output", type=Path, help="Selection JSON")
    args = parser.parse_args()
    extract_data = extract(args.vector)
    args.output.write_text(json.dumps(extract_data,sort_keys=True,separators=(',',':'))+'\n')
