"""Summarise garden regression counts from verify.cpp with Python 3."""
import csv
import json
import math
import sys

with open(sys.argv[1], encoding="utf-8", newline="") as f:
    lines = csv.DictReader(f)
    fields = lines.fieldnames[6:-1]
    rows = [{k: float(v) if k == "us" else int(v) for k, v in row.items()}
            for row in lines]
assert len(rows) == len({r["id"] for r in rows}) and rows, "Missing or repeated pages"


def profile(items):
    n = len(items)
    if not n:
        return None
    totals = {k: sum(r[k] for r in items) for k in fields}
    totals["approaches"] = totals["drives"] + totals["paths"]

    def distribution(key):
        values = sorted(r[key] for r in items)
        return {"mean": round(sum(values) / n, 2),
                "p50": values[(n - 1) // 2],
                "p95": values[math.ceil(n * .95) - 1],
                "maximum": values[-1]}

    return {
        "pages": n,
        "km2": round(.36 * n, 2),
        "pages_with_geometry": sum(r["triangles"] > 0 for r in items),
        "totals": totals,
        "per_216_km2": {k: round(v * 600 / n) for k, v in totals.items()},
        "triangles_per_page": distribution("triangles"),
        "microseconds_per_page": distribution("us"),
    }


result = {"all": profile(rows)}
for tier in (1, 2, 3):
    result[f"tier_{tier}"] = profile([r for r in rows if r["tier"] == tier])
# Reference counts from the core G6 streets build in Streets.hpp. That
# build combines both gardens and roadside planting in one plant count.
result["core_G6_streets_216_km2"] = {"approaches": 6588, "walls": 2417,
                                      "plants": 120290, "cars": 1982}
print(json.dumps(result, indent=2))
