"""Build scenery from the anonymised farm storage catalogue."""
from .stores import *
from ..region import verify
import argparse

def build(final=False,sampled=False,cache=False):
    if cache:
        if final:raise ValueError('Only disposable trials can use a frozen placement')
        d=json.loads((STORE/'fits_trial.json').read_text())
        items=[Site(**x)for x in d['records']];stats=Counter(d['audit'])
    else:items,stats=collect(final,sampled)
    m=Model()
    for item in items:
        if item.kind=='silage_bunker':clamp(m,item,stats)
        else:bin_body(m,item,stats)
    dest=SRC/'monuments'/('silage' if final else 'silage_trial')
    m.save(dest)
    results=verify(dest/'Index.bin')
    assert results['triangles']==m.tris
    report=dict(counts=dict(stats),geometry=results,final=final)
    (dest/'report.json').write_text(json.dumps(report,indent=2))
    print(report)
if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('--final',action='store_true')
    p.add_argument('--sampled',action='store_true')
    p.add_argument('--cache',action='store_true')
    opts=p.parse_args();build(**vars(opts))
