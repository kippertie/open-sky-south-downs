"""Pick a fixed deck level from measured surface heights in metres ODN.

Each centre was read from the open, gridded surface under the precise
pier outline in profile.py. A narrow band around that deck distinguishes
promenade boards from sand revealed below, the railings and arcade roofs.
Keep a separate basis for illustrative heights if a fresh scan lacks
enough valid samples. These are visual reference levels only.
"""
from . import PUBLIC
import numpy as np
BANDS={
 'brighton_palace':9.17,'eastbourne':8.06,'hastings':8.52,'worthing':6.44,'bognor_regis':6.95,
 'bournemouth':5.66,'boscombe':5.74,'swanage':3.66,'yarmouth_iow':2.71,'sandown':6.0,'ryde':3.34,
 'llandudno':8.67,'cromer':7.74,'southend':5.24,'blackpool_north':10.65,'blackpool_central':9.99,
 'blackpool_south':9.56,'saltburn':7.24,'bangor_garth':8.05,'southsea_south_parade':5.68,
 'totland':4.22,'hythe':4.22,'fountain':.66,'clacton':4.73,'britannia':5.43,'st_annes':9.33,
 'beaumaris':5.28,'mumbles':8.86,'penarth':9.04,'aberystwyth':8.51}
def height(r,swath):
    uid=r['uid']
    key=PUBLIC[uid]
    base=4.49 if uid=='w828500145'else BANDS[key]
    if swath is not None:
        grid=swath[2]
        deck=grid[np.abs(grid-base)<.42]
        if len(deck)>31:return float(np.median(deck)),'deck band'
    return base,'deck reference'
