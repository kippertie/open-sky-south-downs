"""Species IDs and original habitat/season parameters for the expanded bird layer."""

from dataclasses import dataclass


@dataclass(frozen=True)
class Species:
    name: str
    scientific: str
    enum: str
    density: float
    duty: float
    midday: float
    seasons: tuple
    spacing: float = 680.
    coastal: bool = False


RESIDENT=(.76,.76,.83,.95,.98,1.,.91,.91,.93,.86,.80,.76)
SUMMER=(0.,0.,.012,.42,.93,1.,1.,.97,.80,.21,.014,0.)
SEA=(.15,.16,.25,.61,.95,1.,.98,.75,.42,.31,.19,.15)
WET=(.76,.77,.88,.91,.92,.88,.82,.85,.95,.96,.91,.82)
COOL=(.92,.91,.88,.80,.73,.72,.75,.90,.98,1.,.98,.97)
UPLAND=(.64,.65,.83,.96,1.,.94,.92,.88,.85,.78,.71,.65)

# Original twelve IDs precede all of these and remain identical.
SPECIES = (
    Species('Grey heron','Ardea cinerea','Heron',.060,.26,.73,WET,1100.),
    Species('Little egret','Egretta garzetta','Egret',.052,.24,.73,WET,1050.),
    Species('Mute swan','Cygnus olor','Swan',.052,.24,.71,WET,1250.),
    Species('Greylag goose','Anser anser','Greylag',.059,.21,.46,COOL,1140.),
    Species('Mallard','Anas platyrhynchos','Mallard',.070,.25,.70,WET,750.),
    Species('Osprey','Pandion haliaetus','Osprey',.021,.21,.91,SUMMER,2250.),
    Species('Northern lapwing','Vanellus vanellus','Lapwing',.042,.26,.76,COOL,920.),
    Species('Eurasian curlew','Numenius arquata','Curlew',.053,.24,.82,COOL,915.,True),
    Species('Common swift','Apus apus','Swift',.057,.29,.92,(0.,0.,0.,.14,.86,1.,1.,.72,.20,0.,0.,0.),720.),
    Species('House martin','Delichon urbicum','Martin',.075,.26,.91,SUMMER,570.),
    Species('Western jackdaw','Coloeus monedula','Jackdaw',.053,.25,.78,RESIDENT,600.),
    Species('Rook','Corvus frugilegus','Rook',.050,.24,.72,RESIDENT,790.),
    Species('Eurasian magpie','Pica pica','Magpie',.047,.20,.78,RESIDENT,580.),
    Species('Common pheasant','Phasianus colchicus','Pheasant',.052,.16,.58,RESIDENT,640.),
    Species('Common tern','Sterna hirundo','Tern',.085,.27,.85,SUMMER,875.,True),
    Species('Peregrine falcon','Falco peregrinus','Peregrine',.020,.23,.86,RESIDENT,1950.),
    Species('Golden eagle','Aquila chrysaetos','Eagle',.026,.21,.90,UPLAND,2350.),
    Species('Western marsh harrier','Circus aeruginosus','MarshHarrier',.027,.26,.79,(.48,.5,.73,.9,1.,1.,.94,.92,.91,.78,.58,.47),1690.),
    Species('Hen harrier','Circus cyaneus','HenHarrier',.025,.23,.80,UPLAND,1850.),
    Species('Atlantic puffin','Fratercula arctica','Puffin',.064,.26,.74,SEA,950.,True),
    Species('Common guillemot','Uria aalge','Guillemot',.097,.26,.72,SEA,940.,True),
    Species('Great cormorant','Phalacrocorax carbo','Cormorant',.062,.25,.71,WET,1050.,True),
    Species('Black-legged kittiwake','Rissa tridactyla','Kittiwake',.060,.29,.81,SEA,890.,True),
    Species('Red grouse','Lagopus lagopus scotica','Grouse',.054,.17,.73,UPLAND,950.),
    Species('Common kingfisher','Alcedo atthis','Kingfisher',.037,.19,.73,WET,880.),
    Species('European goldfinch','Carduelis carduelis','Goldfinch',.051,.22,.70,RESIDENT,600.),
    Species('Eurasian jay','Garrulus glandarius','Jay',.050,.21,.76,RESIDENT,810.),
)
SENSITIVE={'Osprey','Eagle','MarshHarrier','HenHarrier','Peregrine','Grouse','Puffin'}
