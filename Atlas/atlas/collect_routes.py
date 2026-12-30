"""Ingest complete GB path and scrub evidence, prioritising the coast and Lasham."""
from pathlib import Path
import os,concurrent.futures
from lowlevel.footways import extract
from lowlevel.wild import nature
cache=Path(os.environ['XC_CACHE']);out=cache/'rural'
def work(p):
    extract.extract(p,out/'routes')
    nature.extract(p,out/'nature'/(p.name.split('.')[0]+'.natural'))
if __name__=='__main__':
    for d in ['nature','routes']:(out/d).mkdir(parents=True,exist_ok=True)
    order='dorset isle-of-wight hampshire kent west-sussex wales wiltshire gloucestershire north-yorkshire east-sussex berkshire oxfordshire scotland'.split()
    files=sorted((cache/'vector').glob('*.osm.pbf'),key=lambda s:(order.index(s.name.split('.')[0])if s.name.split('.')[0]in order else 500,s.stat().st_size))
    assert len(files)==49
    with concurrent.futures.ProcessPoolExecutor(3)as pool:
        list(pool.map(work,files))
