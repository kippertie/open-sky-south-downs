"""In-flight railway inspection. Keep this order paired with RailExhibit::book."""
import argparse
import json
from pathlib import Path

subjects=[
    ('regional','Regional diesel','A black gangway divides the two cab windows. The engine and cooling gear sit below the saloon.'),
    ('suburban','Suburban electric','A broad windscreen spans the cab. Two sets of double doors sit well inboard of the ends.'),
    ('express','Intercity driving car','The cab windows follow a long, sloping nose. Look for the small light units to either side of the yellow warning panel.'),
    ('tram','Tram driving section','The low step, large windows and short body are easier to make out in the side view. This is one section of a longer tram.'),
    ('regional-centre','Diesel centre car','Single doors at the ends leave room for ten window bays. The engine sits between the bogies.'),
    ('suburban-wire','Electric collector car','A roof-mounted pantograph supplies the train on overhead electric lines. Trains drawing power from a third rail omit this fitting.'),
    ('express-saloon','Intercity saloon','Look for the long run of passenger windows between the doors at each end.'),
    ('express-wire','Intercity collector car','The roof view shows how the pantograph fits between the air conditioning units.'),
    ('tram-centre','Tram passenger section','Suspended between the cab and the centre section, this low-floor saloon has two sets of double doors.'),
    ('goods','Freight locomotive','Each bogie has three axles. Look for the cab at each end and the ventilation grilles along the engine compartment.'),
    ('forty','Long container','One large container spans almost the whole deck. The view from above shows its corrugated roof.'),
    ('twenty','Paired containers','Two short boxes share the wagon. Look for the join on the roof and the separate door ends.'),
    ('partial','Part-loaded wagon','The open part of the deck shows the carrying frame and the position of the bogies.'),
    ('hopper','Empty stone hopper','The sloping sides narrow towards the discharge doors below. Compare the height of the empty rim and the loaded hoppers.'),
    ('stone','Dark stone hopper','The side braces follow the slope of the hopper wall. The top view shows the dark load between the rims.'),
    ('ballast','Ballast hopper','A light-coloured load stands just above the rim of the wagon.'),
    ('tank','Tank wagon','The tank rests on a low frame. Look for the loading point and access walkway along the top.'),
    ('steam','Main line steam engine','The large driving wheels move together. The connecting rods follow the crank pins as the engine travels.'),
    ('corridor','Heritage carriage','Windows and doors run almost the full length of the compartment coach. Small ventilators sit on the curved roof.'),
    ('tank-engine','Narrow gauge steam','A short tank engine pulls small coaches on heritage railways. The engine and carriages scale together on different gauges.'),
    ('little-coach','Narrow gauge carriage','This is the short carriage used on conventional narrow gauge lines. Compare it with the longer mountain saloon.'),
    ('rack-steam','Mountain steam engine','The boiler slopes down towards the chimney to keep it closer to level as the train climbs. The cab sides open onto the footplate.'),
    ('rack-diesel','Mountain diesel','Walkways flank the narrow engine cover. Two axles and a high cab distinguish this engine from the steam version.'),
    ('rack-coach','Mountain carriage','The enclosed timber saloon runs uphill of the locomotive on the rack railway.'),
    ('panorama','Observation carriage','Broad windows give passengers a view up the mountain. On the descent the engine remains on the downhill side.'),
    ('tram-power','Tram centre section','The collector sits above the short central bogie on wired routes. The two longer sections on either side share the support of the centre unit.'),
]
descriptions={code:desc for code,_,desc in subjects}

def make(path):
    path.mkdir(exist_ok=True)
    rows=[]
    with path.with_suffix('.txt').open('w') as views:
        for i,(code,title,desc) in enumerate(subjects):
            code='rail-'+code
            section=('Passenger services' if i<9 or i==25 else 'Goods trains' if i<17 else 'Heritage steam' if i<19
                     else 'Narrow gauge' if i<21 else 'Mountain railway')
            pictures=[]
            for j,(label,az,alt,fill,phase) in enumerate([
                ('Front quarter',-51,13,.845,.214),('Side view',87,5,.874,.613),
                ('Roof and rear',136,33,.827,.82)]):
                key=f'{code}-{j+1}'
                seed=(145031 + 1988*i) & 0xffffffff
                print(key,'rail',i,seed,phase,0,176,0,0,3,az,alt,fill,file=views)
                pictures.append([key,label])
            rows.append(dict(code=code,group='Rail',name=title,note=section,unit='',pictures=pictures))
    path.with_suffix('.json').write_text(json.dumps(rows,ensure_ascii=False,indent=1)+'\n')
    print(len(rows),'railway subjects')


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('path',type=Path)
    make(parser.parse_args().path)
