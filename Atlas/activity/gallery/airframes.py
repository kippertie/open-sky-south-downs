"""Inspection views keyed to the aircraft used in the flight renderer."""
from pathlib import Path
import json
import sys

subjects=[
    ('tourer','High-wing tourer','Light aircraft','A bracing strut on either side joins the cabin to the underside of the wing. The main wheels stay down in flight.'),
    ('robin','Low-wing four-seater','Light aircraft','Look for the upward bend beyond the middle of each wing. This aircraft shares the airframe of the glider tug.'),
    ('regional','Regional turboprop','Passenger aircraft','Short nacelles hang from the high wing. The tailplane sits at the top of the fin, above the propeller wash.'),
    ('regional-final','Turboprop on final','Approaches','The main wheels are mounted low on the fuselage. Look behind the wheel pods to find the rear cabin door.'),
    ('short','Single-aisle jet','Passenger aircraft','The wing bends back from the fuselage and ends in a tall wingtip. Compare the rows of windows and the size of the nacelles with the larger jet.'),
    ('short-final','Single-aisle on final','Approaches','Look along the lower side of the wing to find the flaps, then compare with the clean aircraft.'),
    ('long','Long-haul twin','Passenger aircraft','The wings rise towards their tips. A long row of windows follows the cabin up to the forward doors.'),
    ('long-final','Long-haul twin on final','Approaches','The main bogies carry more wheels than the smaller aircraft. Look at the paired axles and engine mounts from below the nose.'),
    ('single','Single-seat glider','Sailplanes','A short cockpit and fine tail boom distinguish the single-seater. The tips rise into narrow winglets.'),
    ('tandem','Two-seat glider','Sailplanes','Two cockpits in line give the nose a longer profile. Compare it with the shorter single-seater.'),
    ('trainer','Two-seat trainer','Sailplanes','A deeper fuselage, broad outer wings and small tip wheels suit this glider to club training.'),
    ('school','Club trainer','Sailplanes','The same broad training wing with the club paint scheme and a red nose.'),
    ('fast-prop','Long regional turboprop','Passenger aircraft','The main legs fold up into the engine pods. Look for the long, narrow nose and a wider gap between the propellers.'),
    ('extended','Stretched single-aisle jet','Passenger aircraft','Extra cabin sections ahead of and behind the wing lengthen the fuselage while retaining the same nose, tail and wingspan.'),
    ('twin','Widebody twin','Passenger aircraft','A more upright windscreen and a long rear taper distinguish this jet from the larger long-haul twin.'),
    ('fast-prop-final','Long turboprop on final','Approaches','The main wheels descend from high on the wing. Compare the gap between the tyres with the short regional aircraft.'),
    ('extended-final','Stretched jet on final','Approaches','The main gear sits further behind the cockpit to balance the longer cabin. The doors above the nose wheels open outwards.'),
    ('twin-final','Widebody twin on final','Approaches','The lowered flaps project behind the wing. Two axles sit beneath each main leg and carry four tyres.'),
]
descriptions={code:desc for code,_,_,desc in subjects}

def make(path):
    path.mkdir(exist_ok=True)
    rows=[]
    with path.with_suffix('.txt').open('w') as out:
        for i,(key,title,family,desc) in enumerate(subjects):
            code='air-'+key
            pictures=[]
            for num,(label,azimuth,elevation,fill) in enumerate([
                    ('Front quarter',-48,17,.838),('Profile',89,4,.857),('Plan view',-166,63,.839),
                    ('Rear quarter',131,9,.836)]):
                seed=[16493,17259,18015][(i-12)%3] if i>=12 else 7361+(i//2 if i<8 else i)*761
                image=f'{code}-{num+1}'
                print(image,'air',i,seed,.206,0,174,0,0,3,azimuth,elevation,fill,file=out)
                pictures.append([image,label])
            rows.append(dict(group='Aircraft',code=code,name=title,note=family,unit='',pictures=pictures))
    path.with_suffix('.json').write_text(json.dumps(rows,ensure_ascii=False,indent=1)+'\n')
    print(len(rows),'aircraft views')

if __name__=='__main__':
    make(Path(sys.argv[1]))
