# Parish church silhouette supplement

Compiled 2026-12-29 for offline scenery authoring. `churches.py` contains 46
hand-curated church records keyed by the `uid` in `cache/towns/towns.sqlite3`.
It covers Lasham, Bentworth, Medstead, Andover and nearby villages, Cheriton,
Chawton, Whitchurch, Lambourn, Avebury, Marlborough, Bibury, Burford, South
Downs villages, Denbigh, Nefyn, Talgarth, Cotswold Edge, Challock, Shanklin,
Bonchurch, Niton, Brading and the Jurassic Coast.

Import with `from atlas.monuments.parishes import CHURCHES, validate`. Records
use `tower_type` codes such as `tower`, `bellcote`, `spire`, `broach_spire`,
`crossing_tower`, `round`, and `cupola`. `placement` is relative to the nave
(`west_end`, `central`, `east_end`, or an offset cardinal direction). `material`
and `roofline` are short paraphrases, not renderer parameters. A `None` value
means the source did not establish a defensible description. Keep those blanks
blank instead of filling them from a generic church template.

`evidence_url` points to the public building record or local parish / council
description. `source_note` records the part used and qualifications. Historic
England National Heritage List descriptions are used where available, with
Church in Wales heritage records, local authority material, Church of England
building records, and named parish or heritage organisations for Wales and the
Isle of Wight. Text is paraphrased; no source images or extended source wording
are included. The sources may describe historic listing fabric and can predate
later repairs. A listing is not a survey of present condition.

UID validation can be run from `work/atlas` with:

```python
import sqlite3
from atlas.monuments.parishes import validate

db = sqlite3.connect("cache/towns/towns.sqlite3")
uids = {row[0] for row in db.execute("select uid from feature")}
assert not validate(uids)
```

The validator detects duplicate literal UIDs in the module and flags keys not
present in the supplied catalogue UID set. It also checks each entry has a
name and source link. Review the cited evidence before turning any qualitative
note into geometry or a material colour.
