"""Road catalogue. Compile activity/roads/cars.cpp to refresh models.tsv."""
import csv

def passenger(f,folder):
    models=folder/'roads/models.tsv'
    if not models.exists():return
    descriptions={1:'Passenger car',2:'Estate and family',3:'Vans and campers',14:'Pickup',15:'Four-wheel drives and crossovers',10:'Emergency services'}
    for item in csv.DictReader(models.open(),delimiter='\t'):
        i=int(item['index'])
        key=item['key']
        model=int(item['model'])
        name=item['name']
        unit=f"{float(item['axle']):.2f} m wheelbase"
        f.subject('motor-'+key,'Roads',name,descriptions[model],unit)
        # Deliberately include a handful of rarer finishes in the index.
        # In flight the uncurated catalogue uses the MOT-weighted draws.
        hero={'city':314, 'classic':98, 'hot':2, 'round':348, 'executive':2,
              'people-carrier':244, 'soft-roader':136, 'short-4x4':98,
              'double-cab':9, 'pickup-sport':11, 'camper-old':136,
              'high-trade':2, 'service':69, 'minibus':69, 'roadster':11}.get(key,1109+5711*i)
        extra=2331+floorhash(119*i+23)%180191
        if model==10:extra=hero
        angle=-1 if i%3 else 1
        high=18 if key in ['cycle-rack','boat-rack','camper','roadster','folding-roof','high-trade','single-cab'] else 13
        f.capture('Front quarter','motor',i,hero,.18,0,174,0,0,3,angle*(54+i%6),high,.8)
        f.capture('Rear quarter','motor',i,hero,.18,0,174,0,0,3,-angle*(127+i%8),19,.804)
        f.capture('From above','motor',i,extra,.61,0,174,0,0,3,68 if angle>0 else -117,52,.786)
        f.capture('Side profile','motor',i,hero,.18,0,174,0,0,3,angle*90,2,.833)
        f.capture('Bonnet line','motor',i,hero,.18,0,174,0,0,3,-angle*24,6,.788)
def floorhash(x):
    x=((x^(x>>16))*0x7feb352d)&0xffffffff
    x=((x^(x>>15))*0x846ca68b)&0xffffffff
    return x^(x>>16)

descriptions={
 'city':'The wheels sit close to the corners. A long door and a very short boot leave room for a deep side window.',
 'micro':'The contrasting roof follows the curve of the small cabin. The short bonnet ends at a pair of round lamps.',
 'supermini':'The rear doors tuck into the wheel arches. The short tail and wide hatch make a different shape from the three-door cars.',
 'small-ev':'A dark cap runs over the roof and down the pillars of this little electric car. A slim strip joins the lamps across the closed nose.',
 'hatch':'A long side window is divided at the centre post. The rear glass drops steeply below the short lip of the tailgate.',
 'hot':'Broad tyres and a lower roof change the stance of this three-door hatch. A small wing projects above the rear wiper.',
 'classic':'A short wheelbase, upright pillars and round headlamps give this light two-door car a distinctive outline.',
 'liftback':'The rear glass runs well into the tail. Compare it with the shorter back window and separate boot of the saloon.',
 'saloon':'A long bonnet leads back to a relatively short cabin. From above, the separate boot forms a third section behind the rear glass.',
 'touring-ev':'A broad glass roof continues the line of the windscreen. The smooth nose has a narrow cooling slot low in the bumper.',
 'coupe':'Two long doors and a steep sweep down to the boot give the car its low profile. The side view shows the short rear quarter window.',
 'roadster':'A driver sits on the right, ahead of the small rollover hoops. The stowed roof leaves the seats visible from above.',
 'compact-saloon':'The slim rear pillars meet a short boot lid. The smaller wheelbase is clearest in comparison with the executive saloon.',
 'round':'Round lamps and a contrasting roof frame the high glasshouse. The rear side panels have no doors.',
 'folding-roof':'The open cabin has a low windscreen, separate headrests and a pair of rollover hoops. The roof stows behind the seats.',
 'estate':'Rails follow the long roof from just behind the windscreen to the rear hatch. The side view shows how far the load space extends beyond the back axle.',
 'executive':'Roof rails run beside a large dark glass panel. The tailgate leans forward further than on the square-tail estate.',
 'people-carrier':'A high roof continues over the rear seats. The windscreen reaches forward over a shallow bonnet.',
 'compact-mpv':'The high seating position and short bonnet fit over a smaller wheelbase. Glass fills most of the roof between the gutters.',
 'older-estate':'Narrow roof posts meet a steep tailgate. The pronounced rear overhang and raised rails are easiest to spot from above.',
 'cross':'Larger wheels and dark protective trim lift the long estate body. A pair of rails runs along the outer edges of the roof.',
 'roof-box':'Two crossbars support a low, rounded luggage box. The lid tapers towards the front above the windscreen.',
 'cycle-rack':'A single bicycle sits in a wheel channel above the estate. Look for the gap under the frame and the rack across the roof rails.',
 'boat-rack':'A sea kayak reaches almost the full length of the car. Two straps hold the curved hull to the transverse bars.',
 'small-crossover':'Dark wheel arches and a contrasting roof give this small car a taller profile than the supermini.',
 'crossover':'The roofline drops at the rear over a broad hatch. Protective trim frames the larger wheels.',
 'sport-utility':'A broad roof with dark glazing sits high above the road. The body continues well behind the rear wheels.',
 'utility':'The square body has a contrasting roof and tall windows. The rear view shows the spare wheel mounted across the back door.',
 'short-4x4':'Wide wheel arches and a full-size spare stand out on this short three-door body.',
 'electric-utility':'The glass roof follows a long curve down to the tail. The front panel is smooth above a low cooling slot.',
 'trail':'The expedition rack carries two separate loads. The spare wheel mounts against the rear door, clear of the roof luggage.',
 'soft-roader':'The upright rear window and long roof rails distinguish this compact utility body from the lower crossovers.',
 'holiday':'A dark roof box sits on transverse bars. Its upper shell is broader at the back and narrows towards the bonnet.',
 'performance':'The raised body sits over broad wheels. The rear glass slopes into a short tail below the glazed roof.',
 'double-cab':'Four doors leave a short open load bed. Seen from above, the wheel housings flank a ribbed floor.',
 'pickup-cap':'A glazed canopy covers the bed behind a separate cab. The back window and two side panes are deeply tinted.',
 'single-cab':'The short cab makes room for a long load bed. A metal tool chest and a smaller box sit behind the driver.',
 'pickup-sport':'Polished tubes brace the rear of the cab. Their diagonal supports are visible inside the open load bed.',
 'farm':'An upright single cab, high step and exposed rack distinguish this work vehicle. A tool chest takes up one side of the bed.',
 'panel':'The side door slides along a recessed rail. The rear doors have separate pressings, hinges and upright lamps.',
 'small-van':'A short wheelbase and low roof keep the panel van close to car height. Only the front doors have side windows.',
 'high-top':'The roof rises above the top of the windscreen. The long unglazed sides follow the high, square load space.',
 'electric-van':'A closed front panel and low intake replace the usual open grille. Contrasting panels mark the sliding side doors.',
 'trades':'A double ladder and a shorter single ladder lie on roof bars. The overhead view shows their separate runs of rungs.',
 'high-trade':'Roof ladders sit high above the cab. Compare the raised roof and long wheelbase with the smaller trades van.',
 'crew':'Dark side windows bring light to the second row. Solid rear panels enclose the cargo space behind the crew.',
 'minibus':'Tall windows run back along the passenger cabin. The overhead view shows the raised roof over the long wheelbase.',
 'camper':'A long awning folds against one side of the roof. The two roof vents sit behind the cab above the living space.',
 'camper-old':'A raised roof panel, broad lower body colour and round lamps distinguish this short, forward-control camper.',
 'motorhome':'Cabin windows sit at different heights above the side stripe. The overhead view shows two roof vents beside the awning.',
 'service':'A short amber light bar and roof bars sit above the side graphics. The body has a sliding door and two rear doors.',
 'patrol-estate':'Two rows of blue and yellow markings follow the long flank. Red and yellow chevrons cross the tail below the rear glass.',
 'patrol-suv':'The tall roof carries a light bar and aerial markings. The side panels curve over enlarged wheel arches.',
 'patrol-hatch':'The alternating blue lamps sit across a short roof. The checked side markings continue around the rear wheel arch.',
 'patrol-saloon':'A separate boot carries the rear markings. The roof panel and light bar sit between the steeply raked screens.',
}

