import json
from pathlib import Path
here=Path(__file__).parent
def coords():
    # west inclusive, east exclusive, 12 km bands from N91.8
    for a,b,w,e in [(0,1,-12,9),(1,3,-13,9),(3,4,-12,9),(4,5,-11,7),(5,7,-10,5),(7,10,-9,5),(10,13,-9,6),(13,15,-8,7),(15,17,-7,7),(17,19,-5,6),(19,21,-3,5),(21,24,-2,4),(24,26,-1,4)]:
        for j in range(a,b):
            for i in range(w,e):yield (460000+12000*i,91800+12000*j)
def old(e,n):return e>=460000 and ((e+12000<=568000 and n+12000<=132000) or (e+12000<=488800 and n+12000<=152400))
if __name__=='__main__':
    area=list(coords()); warm=json.loads((here/'initial.json').read_text())
    blocks=sorted([b for b in area if not old(*b)],key=lambda b:(list(b) not in warm,(b[0]-454000)**2+(b[1]-147000)**2))
    print(len(area),len(blocks),len(area)*144)
    for name,subset in [('extent',area),('region',blocks)]: (here/(name+'.json')).write_text(json.dumps(subset))
