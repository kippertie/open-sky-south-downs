"""Commercial variants shared with the UK traffic scheduler."""

# name, traffic class, body, gallery title, distinguishing feature
subjects=(
 ('curtain',6,0,'Curtainsider','Vertical straps along the lower rail tension the side curtains. In the turn, the trailer pivots behind the tractor and cuts inside its path.'),
 ('high',6,1,'High-volume trailer','A raised box gives this trailer a taller roofline. The sheet, rear doors and tri-axle running gear follow the tractor on a separate heading.'),
 ('chiller',6,2,'Refrigerated trailer','The cooling unit projects over the coupling behind the cab. Look for the paired latches on the insulated rear doors.'),
 ('container',6,3,'Container artic','A corrugated steel box with ridges along the roof and sides. The coupling and back wheels follow separate points on the bend.'),
 ('tanker',6,4,'Road tanker','A cylindrical tank sits in saddles over the chassis. The three hatches and a walkway along the crown are easiest to see from above.'),
 ('pallets',6,5,'Flatbed artic','Two rows of strapped loads sit behind a headboard. The cab has a lower roof than it does with a tall box trailer.'),
 ('curtain-day',5,0,'Two-axle curtainsider','A short day cab sits just ahead of the curtains. Its single rear axle leaves space for a long fuel tank below the bed.'),
 ('tandem',5,1,'Three-axle curtainsider','The two rear axles share the weight of the bed. The cab and body turn together on a single chassis.'),
 ('cold-day',5,2,'Chilled delivery lorry','An insulated body rides on a two-axle chassis, with a cooling pack above the cab.'),
 ('port',5,3,'Rigid container lorry','The ridges along the container sides continue across the roof. Look for the pair of rear axles under the box.'),
 ('aggregate',5,4,'Eight-wheel tipper','A raised guard protects the cab. Look down into the tapered bed for the uneven load of aggregate between the rails.'),
 ('mixer',5,5,'Concrete mixer','A pair of front axles supports the cab. The drum tapers towards the rear hopper, ladder and delivery chute.'),
 ('refuse',5,6,'Refuse lorry','The short cab has a low windscreen. Behind the sloping rear hopper, two bin lifts sit between the handrails and steps.'),
 ('merchant',5,7,'Builders’ merchant lorry','A folded lifting arm sits behind the cab. Straps secure the loads on the bed between the drop sides.'),
 ('box',13,0,'Luton box van','A sloping fairing joins the cab to the high box. The engine sits ahead of the driver, giving this van a short bonnet.'),
 ('trade',13,1,'Dropside flatbed','A light two-axle chassis carries an open bed with removable sides and paired pallet loads.'),
 ('chilled',13,2,'Chilled box van','The refrigeration unit above the driver takes the place of the deep fairing on the ordinary Luton van.'),
 ('fire',12,0,'Fire appliance','A long two-row crew cab leaves space for shuttered equipment lockers. A pair of nested ladders runs almost the full length of the roof.'),
 ('ambulance',11,0,'Box ambulance','A separate module holds the rear and side doors. Look for the rear step, high-visibility markings and roof vents.'),
 ('country',7,1,'Single-door bus','One entrance opens onto the pavement. Behind it, an uninterrupted row of seats extends to the raised engine compartment.'),
 ('city',7,0,'Two-door city bus','Two pairs of doors serve the low floor. Look for the space between the axles and the ventilation grilles below the last row.'),
 ('deck',9,0,'City double-decker','The upper saloon runs across the front, above the destination display. The lower saloon has two doors on the left.'),
 ('deck-local',9,1,'Regional double-decker','A single front entrance serves both decks. The upper windows run close to the gentle curve of the roof.'),
 ('tour',8,0,'Touring coach','The passenger seats sit high above a row of luggage lockers. The driver sits lower, behind the deep windscreen.'),
 ('axle',8,1,'Three-axle coach','An extra rear axle supports the longer body. The higher view shows two fans, the roof unit and escape hatches.'),
)
copy={item[0]:item[-1] for item in subjects}

def freight(f):
    for i,(key,model,style,name,detail) in enumerate(subjects):
        kind={6:"Articulated lorries",5:"Rigid lorries",13:"Commercial vans",12:"Emergency services",
              11:"Emergency services",7:"Local services",8:"Motor coaches",9:"Local services"}[model]
        f.subject("freight-"+key,"Heavy vehicles",name,kind)
        seed={ 'deck':456,'fire':881,'ambulance':989,'curtain':3701,'city':2269,
               'aggregate':4224,'axle':2127,'mixer':1933,'refuse':1301,'merchant':1822,
               'box':331,'high':4093,'tour':2253 }.get(key,1149+model*104+style*311)
        bus=model in (7,8,9)
        f.capture("Front quarter","lorry",model,seed,.18,style,175,0,0.,3,47 if bus else -48,13,.84)
        f.capture("Rear quarter","lorry",model,seed,.51,style,175,0,0.,3,-124 if bus else 128,21,.828)
        f.capture("Side view","lorry",model,seed,.248,style,175,0,0.,3,84,4,.86)
        f.capture("In a turn" if model==6 else "From above","lorry",model,
            seed if model in (11,12) else seed+9317,.715,style,175,0,.342 if model==6 else 0.,3,-68,47,.823)

