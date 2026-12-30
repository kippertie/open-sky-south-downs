"""Training circuits for this edition only. OS NamedPlace, mapped aerodromes, GeoNames and simulator release points."""
from pathlib import Path
import json,collections,shapely as sh,csv
work=Path(__file__).resolve().parents[1]
area=sh.union_all([sh.box(x,y,x+12000,y+12000) for x,y in json.loads((work/'extent.json').read_text())])
locations={'Lasham':(467775,143582),'Parham':(507348,114988),'Ringmer':(548089,114049),
'Rivar Hill':(432010,160414),'Aston Down':(390958,200799),'Keevil':(392277,157118),'Nympsfield':(380524,201752),
'Husbands Bosworth':(465060,282765),'Cranwell':(500885,349555),'Saltby':(486720,326484),
'Bidford-on-Avon':(410323,248900),'Membury':(430467,175812),'Upavon':(415269,154288),
'Bicester':(459802,224600),'Dunstable':(500142,219924),'Great Gransden':(529077,255106),'Shobdon':(339964,260978),
'Popham':(453443,144252),'Salisbury':(414412,130017),'Yeovil':(355685,115985),'Tiverton':(295161,112498),
'Crediton':(283778,99493),'Exeter':(292275,92666),'Chard':(332128,108578),'Shaftesbury':(386532,122895),
'Horsham':(517291,130642),'Uckfield':(547258,120987),'Tenterden':(588409,133338),'Ashford':(601099,142506),
'Billingshurst':(508554,125999),'East Grinstead':(539633,137950),'Cranbrook':(577647,136092)}
circuits=collections.defaultdict(list)
for name,i,p,e,n in list(csv.reader(open(work/'airfields/circuits.csv')))[1:]:
    locations.setdefault(p,(int(e),int(n)));circuits[name].append(p)
for name,pts in [('Hampshire local',['Popham','Whitchurch']),('East Devon',['Salisbury','Yeovil','Tiverton','Crediton','Exeter','Chard','Shaftesbury']),('Kent and the Weald',['Billingshurst','Uckfield','Tenterden','Ashford','Cranbrook','East Grinstead','Horsham'])]:
    circuits[name]=['Lasham',*pts,'Lasham']
locations['Whitchurch']=(446400,147400)
lines=[];header=['#pragma once','#include "Task.hpp"','namespace xc {','struct Circuit { const char *title; std::vector<instrument::Site> points; };','inline const std::vector<Circuit> circuits={']
for name,pts in circuits.items():
    line=sh.LineString([locations[p] for p in pts]);assert area.contains(line)
    margin=area.boundary.distance(line)
    dist=line.length/1000
    print(name,round(dist,1),round(margin));assert margin>=7000
    text='    {"'+name+'", {\n'
    for p in pts:
        e,n=locations[p];text+='        {"'+p+'",'+str(e-502000)+','+str(n-108000)+',""},\n'
    lines.append((dist,text+'    }},'))
header.extend(q for _,q in sorted(lines));header+=['};','}']
(work/'sky/src/XCRoutes.hpp').write_text('\n'.join(header)+'\n')

# Short, open scenery flights. Each begins on the approach to the first
# landmark. Use separate data so they do not seed the long-distance traffic.
tours=[
 ('Salisbury Plain', [('Approach from the south',413080,126880),('Salisbury Cathedral',414299,129533),('Stonehenge',412246,142194),('Bulford Kiwi',420006,143915),('Upavon Airfield',415269,154288)]),
 ('White Horses and Avebury', [('Vale of White Horse',427850,187680),('Uffington White Horse',430129,186628),('Hackpen White Horse',412771,174847),('Avebury stone circle',410260,169960),('Cherhill White Horse',404983,169577),('Devizes White Horse',401593,164141),('Westbury White Horse',389842,151615)]),
 ('Windsor and the Chilterns', [('Thames at Windsor',494200,175800),('Windsor Castle',496810,176965),('Booker',483900,191700),('Whiteleaf Cross',482149,203989),('Whipsnade White Lion',499671,217658),('London Gliding Club',500142,219924)]),
 ('Cambridge and the Fens', [('Cambridge South',544180,254820),('Cambridge',544900,258400),('Ely Cathedral',554120,280255),('Great Gransden',529077,255106),('Cambridge City Airport',548726,258540)]),
 ('Fovant and the chalk downs', [('Fovant hills',398980,129820),('Fovant Badges',401630,128310),('Map of Australia',404300,129167),('Lamb Down',398384,139389),('Westbury White Horse',389842,151615),('Keevil Airfield',392277,157118)])]
lines=['#pragma once','#include "XCRoutes.hpp"','namespace xc {','inline const std::vector<Circuit> visits={']
for title,points in tours:
    line=sh.LineString([(x,y) for _,x,y in points])
    assert area.contains(line) and area.boundary.distance(line)>4600
    print(title,round(line.length/1000,1),round(area.boundary.distance(line)))
    lines.append('    {"'+title+'", {')
    for p,e,n in points:lines.append('        {"'+p+'",'+str(e-502000)+','+str(n-108000)+',""},')
    lines.append('    }},')
lines.extend(['};','inline const Circuit& example(size_t n){','    return n<circuits.size()?circuits.at(n):visits.at(n-circuits.size());','}','}'])
(work/'sky/src/XCVisits.hpp').write_text('\n'.join(lines)+'\n')
