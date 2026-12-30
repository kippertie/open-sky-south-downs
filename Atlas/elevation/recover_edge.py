"""Reprocess complete, clipped frontiers after collect.py has logged a failure."""
from collect import path_for,publish,validate,Path,argparse
import re

def recover(root,log):
    text=log.read_text()
    fail=re.findall('^ERROR (first|dtm) ([0-9]+) ([0-9]+) ',text,re.MULTILINE)
    # Recover a completed clipped reply after a stopped retrying worker.
    fail.extend(re.findall(r'^Retry (dtm|first)-(\d+)-(\d+)\.tif .*Unexpected 5 m WCS grid',text,re.MULTILINE))
    for band,x,y in sorted(set(fail)):
        e,n=int(x),int(y)
        p=path_for(root,band,e,n);raw=p.with_suffix('.partial')
        if not raw.exists() or p.exists():continue
        rec=publish(raw,band,e,n)
        assert validate(p,band,e,n)['sha256']==rec['sha256']
        print(band,e,n,rec.get('coverage_bounds'),rec['valid'],'unchanged and re-read')
if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('cache',type=Path);p.add_argument('log',type=Path)
    cfg=p.parse_args();recover(cfg.cache,cfg.log)

