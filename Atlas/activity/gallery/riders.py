"""Street and trail pairs. Names, order and dimensions come from the fleet."""
from pathlib import Path
import re

def bicycles(f):
    path=Path(__file__).resolve().parents[2]/"sky/src/RoadRiders.hpp"
    entries=re.findall(r'^\s*\{"([a-z-]+)","([^"]+)",([.0-9]+),',path.read_text(),re.M)
    assert { t[0] for t in entries } == descriptions.keys()
    def shape(seed):
        x=(seed+39123)&0xffffffff
        x=((x^(x>>16))*0x7feb352d)&0xffffffff
        x=((x^(x>>15))*0x846ca68b)&0xffffffff
        v=(x^(x>>16))%100
        return 0 if v<51 else 1 if v<79 else 2
    for i,(key,title,base) in enumerate(entries):
        bike=i>=8
        seed=871+i*503
        kind='Pedal cycles' if bike else 'Scooters' if i in {5,7} else 'Motorcycles'
        f.subject('ride-'+key,'Two wheels',title,kind,f"{float(base):.2f} m wheelbase")
        f.capture("From the side","ride",i,seed,.173,0,175,0,0.,3,-69,8,.828)
        f.capture("On a bend","ride",i,seed,.446,0,175,0,-.132 if bike else -.242,3,34,13,.822)
        f.capture("Rear quarter","ride",i,seed,.642,0,175,0,0.,3,-137,19,.805)
        other=seed+27859
        while shape(seed)==shape(other):other+=1
        f.capture("Another rider","ride",i,other,.91,0,175,0,.098 if bike else .126,3,65 if i%2 else -57,41,.817)
        f.capture("Head on","ride",i,seed,.173,0,175,0,0.,3,0,5,.819)
descriptions={
'road':"The narrow seat meets a fuller tank. Exposed exhaust pipes run under the engine and turn up to the silencer on the right.",
'sports':"Low bars bring the rider forward over the tank. Look for the short screen, close fairing and upswept seat.",
'tourer':"A tall screen shelters the rider. Matched panniers flank the rear wheel and a separate case sits behind the passenger seat.",
'adventure':"Look for the large front wheel, wide bars, wire spokes and hard panniers. The rider sits high above the pegs.",
'commuter':"Narrow tyres, an exposed frame and a short tank give this machine a slimmer profile. The rider carries a rucksack.",
'scooter':"The rider’s feet sit forward on a low floor between the seat and the front leg shield.",
'classic':"The round headlamp, separate dials, spoked wheels and twin silencers give the bike a period outline.",
'courier':"A high delivery case sits above the small rear wheel. The step through the body is visible from the side.",
'road-cycle':"The rider reaches forward to low drop bars. Switch to the turn to see how the knee and ankle follow the crank.",
'hybrid':"The flat bars sit higher than on a road bike. Look for the changing angle of the rider’s legs on the pedals.",
'mountain':"Wider tyres, a sloping frame and a long front fork distinguish the trail bike. The rider carries a small pack.",
'touring-cycle':"Drop bars and two rear panniers. The bags hang from the rack on either side of the back wheel.",
'electric-cycle':"A low step, thick down tube and bottom bracket housing distinguish the assisted bicycle. Look for a single rear bag.",
'messenger':"A square delivery pack rides high on the courier’s shoulders. The rider uses wide bars and a short stem.",
}
