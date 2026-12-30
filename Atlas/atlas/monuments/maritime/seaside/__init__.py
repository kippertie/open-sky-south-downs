"""Selected seaside pier evidence for maritime scenery work."""

from .piers import HISTORIC_ONLY, PIERS

__all__ = ("HISTORIC_ONLY", "PIERS")

# Supplementary mapped names from the same OSM extracts. These use the
# deck and overwater survey alone, without the individual historic cues.
PUBLIC={uid:key for key,r in PIERS.items() for uid in r['geometry_ids']}
PUBLIC.update({'w119441903':'totland','w44774086':'hythe','w43838160':'fountain',
    'w65033641':'clacton','w37588977':'britannia','w43083660':'st_annes',
    'w8070894':'beaumaris','w8285768':'mumbles','w26961329':'penarth','w55217440':'aberystwyth'})
# This leisure park is on the promenade and remains attached to the land.
LAND={'w192089899'}
EXCLUDE={uid for r in HISTORIC_ONLY.values()for uid in r['geometry_ids']}|LAND

