"""Second look at the registered gable contacts ranked by flight priority."""
from .examine import sample_one, reopen
def prepare():
    from atlas.houses.rowscan import json,ROOT
    from atlas.surface.scope import score
    d=json.loads((ROOT/'logs/rowsJ.json').read_bytes())['examples']
    rank=score()
    def merit(i):
     q=d[i];u=(int(q['y'])+4200)//600;v=(int(q['x'])-64000)//600
     return float(rank[u,v])+.041*min(q['w'],9)+.41*(q['span']-1.5)+.24*(q['group']>=3)
    worst=[i for i,q in enumerate(d)if q['touching']]
    target=[i for i in worst if d[i]['d']=='sparse']
    for k in ('intermediate','dense'):
     target+=sorted([i for i in worst if d[i]['d']==k],key=merit,reverse=True)[:8]
    target+= [i for i in worst if 5 in d[i]['kinds'] and i not in target]
    return d,target
if __name__=='__main__':
    from concurrent.futures import ProcessPoolExecutor
    seq,target=prepare()
    print(target)
    with ProcessPoolExecutor(2) as pp:
        list(pp.map(sample_one,[('joinJ'+str(i),seq[i]) for i in target]))
