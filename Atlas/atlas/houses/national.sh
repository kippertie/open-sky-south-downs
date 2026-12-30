#!/bin/bash
# Refit the same set of full panels end-to-end. Old addresses and source
# polygons are never among the files installed in the finished scenery.
set -euo pipefail
jobs=${1:-6}
python -um atlas.houses.test_notches
python -um atlas.houses.test_purpose
python -um atlas.houses.test_passages
python -um atlas.houses.batch --jobs "$jobs"
python -um atlas.houses.downs
python -um atlas.houses.decorate --jobs 5
python -um atlas.houses.decorate --verify --jobs 5
python -um atlas.houses.grounds.beds --verify --jobs 4
python -u - <<'PY'
from atlas.houses.batch import *
sig=checksum()
tot=collections.Counter()
stale=[]
for tile in sorted(full):
    if not valid(tile,DEST,sig):
        stale.append(name(*tile));continue
    meta=json.loads(statpath(tile,DEST).read_bytes())
    tot.update({k:v for k,v in meta.items()if isinstance(v,int)and k not in ('x','y','fine')})
if stale:raise ValueError((len(stale),stale[:5]))
stamp('consistent housing layouts',sig,len(full),dict(tot))
write(cache/'stats/pack-totals.json',json.dumps(dict(recipe=sig,tiles=len(full),counts=tot)).encode())
PY
