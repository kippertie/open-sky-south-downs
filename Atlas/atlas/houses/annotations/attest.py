"""Read selected host building tags from the same OSM snapshots.

This does not extract building geometries again. The only accepted supplemental
fields are a controlled use class and explicit physical material tags.
"""

from __future__ import annotations

from collections import defaultdict
from concurrent.futures import ProcessPoolExecutor, as_completed
import json

import osmium

from .tags import building_scope, materials

ATTEST = """
    UPDATE feature AS f
    SET
        annotations = CASE
            WHEN h.scope!='unclassified' AND coalesce(json_extract(f.annotations,'$.scope_basis'),'')
                 NOT IN ('feature_tags','model_catalogue','mapped_airfield_or_military')
            THEN json_set(
                CASE WHEN f.uid!=h.uid AND h.materials!='{}' THEN
                    json_set(f.annotations,'$.host_materials',json(h.materials))
                ELSE f.annotations END,
                '$.scope_basis','host_tags'
            )
            WHEN f.uid!=h.uid AND h.materials!='{}'
            THEN json_set(f.annotations,'$.host_materials',json(h.materials))
            ELSE f.annotations
        END,
        scope = CASE
            WHEN h.scope!='unclassified' AND coalesce(json_extract(f.annotations,'$.scope_basis'),'')
                 NOT IN ('feature_tags','model_catalogue','mapped_airfield_or_military')
            THEN h.scope ELSE f.scope
        END
    FROM host_tags AS h
    WHERE f.host_region=h.region AND f.host_uid=h.uid
"""


def selected_tags(path, region, ids):
    ways, relations = set(), set()
    for uid in ids:
        if uid[0] == "w":
            ways.add(int(uid[1:]))
        elif uid[0] == "r":
            relations.add(int(uid[1:]))
    matches = []
    wanted = ways | relations
    if not wanted:
        return matches
    types = osmium.osm.WAY | osmium.osm.RELATION
    objects = (osmium.FileProcessor(path, types, thread_pool=osmium.io.ThreadPool(1))
               .with_filter(osmium.filter.IdFilter(wanted))
               .with_filter(osmium.filter.KeyFilter("building", "building:part")))
    for obj in objects:
        is_way = obj.is_way()
        if obj.id not in (ways if is_way else relations):
            continue
        uid = ("w" if is_way else "r") + str(obj.id)
        tags = obj.tags
        matches.append((region, uid, building_scope(tags), json.dumps(materials(tags), sort_keys=True)))
    return matches


def enrich(cache, db, workers):
    selected = defaultdict(list)
    for source, uid in db.execute(
            "SELECT DISTINCT host_region,host_uid FROM feature WHERE host_uid IS NOT NULL"):
        selected[source].append(uid)
    db.execute("""
        CREATE TEMP TABLE host_tags(
            region TEXT, uid TEXT, scope TEXT, materials TEXT, PRIMARY KEY(region,uid)
        ) WITHOUT ROWID
    """)
    inputs = sorted(((cache / "vector" / f"{region}.osm.pbf", region, ids)
                     for region, ids in selected.items()), key=lambda entry: -entry[0].stat().st_size)
    matched = 0
    with ProcessPoolExecutor(max_workers=workers) as pool:
        tasks = [pool.submit(selected_tags, *entry) for entry in inputs]
        for future in as_completed(tasks):
            rows = future.result()
            matched += len(rows)
            db.executemany("INSERT OR REPLACE INTO host_tags VALUES (?,?,?,?)", rows)
    db.execute(ATTEST)
    db.execute("DROP TABLE host_tags")
    return {"building_tag_hosts_requested": sum(map(len, selected.values())), "building_tag_hosts_matched": matched}
