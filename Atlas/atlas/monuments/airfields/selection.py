"""Keep club evidence separate from pre-existing scenery and flight space."""

from dataclasses import dataclass
import json
from math import atan2, cos, radians
from pathlib import Path

import shapely as sh

from ...clubs import club_catalogue as clubs
from ..fabric import quad


FRAME = (502000, 108000)
# ClubSites.hpp contains these maintained ground scenes, in scene coordinates.
LEGACY_BOUNDS = {
    "Lasham": (-35352, 34720, -33048, 36144),
    "Parham": (4780, 6436, 5896, 7364),
    "Ringmer": (45536, 5735, 46656, 6663),
    "Bognor": (-7788, -7540, -7052, -6220),
    "Odiham": (-29216, 40016, -26848, 41936),
    "Goodwood": (-15480, -1312, -13880, 64),
    "Shoreham": (17416, -3312, 18856, -1840),
}
HISTORIC = frozenset(("Chiltern Park", "Long Marston", "Spilsby", "Rougham", "Winthorpe", "Cross Hayes"))
OPEN_GROUND = frozenset(("Latrigg", "Wythop Hall Farm", "Dunstable", "Snitterfield"))
SHARED = frozenset(("Carlisle Airport", "Gamston", "Keevil", "Lee On Solent", "Llanbedr", "Middle Wallop",
                    "Oban", "Upavon", "Walney Island", "Wattisham", "Weston On The Green", "Wycombe Air Park"))
PRIMARY = frozenset(("hangar", "clubhouse", "terminal", "control_tower"))
HARD = frozenset(("asphalt", "grooved_asphalt", "concrete", "paved", "concrete:plates",
                  "paving_stones", "tarmac", "bitumen", "sett"))
MAPPED_SURFACE = frozenset(("apron", "taxiway", "vehicle_parking", "trailer_parking",
                            "aeronautical_parking", "holding_position", "helipad"))


def bng(x, y):
    return x + FRAME[0], y + FRAME[1]


def union(geoms):
    return sh.union_all(list(geoms))


def ratio(a, b):
    if a.is_empty or b.is_empty or not a.intersects(b):
        return 0.
    return a.intersection(b).area / min(a.area, b.area)


def same_outline(a, b, share=.55):
    return bool(a is not None and b is not None and min(a.area, b.area) > 0. and ratio(a, b) >= share)


@dataclass(frozen=True)
class LegacyStrip:
    axis: object
    width: float
    kind: int

    @property
    def angle(self):
        a, b = self.axis.coords[0], self.axis.coords[-1]
        return atan2(b[1] - a[1], b[0] - a[0])

    def coincides(self, other):
        centre = other.interpolate(.5, normalized=True)
        if self.axis.distance(centre) > .5 * self.width + 8.:
            return False
        a, b = other.coords[0], other.coords[-1]
        if abs(cos(self.angle - atan2(b[1] - a[1], b[0] - a[0]))) < .965:
            return False
        common = other.intersection(self.axis.buffer(max(7., .55 * self.width), cap_style="square")).length
        return common >= .62 * min(other.length, self.axis.length)


class Legacy:
    def __init__(self, resource, marks=None):
        self.scenes = {name: sh.box(*bng(*extent[:2]), *bng(*extent[2:])) for name, extent in LEGACY_BOUNDS.items()}
        self.maintained = union(self.scenes.values())
        self.sheds = []
        self.shed_ids = []
        with (resource / "ClubHouses.tsv").open() as f:
            for line in f:
                x, y, length, width, a, _h, _kind, ident = map(float, line.split())
                # Guard the existing file's physical footprint and a short
                # gutter for authored cladding, doors and outbuildings.
                self.sheds.append(sh.Polygon(quad(bng(x, y), -radians(a), length, width)).buffer(3.))
                self.shed_ids.append(int(ident))
        if len(self.sheds) != 57:
            raise ValueError("Expected the 57 installed hand-authored club building placements")
        self.strips = []
        self.socks = []
        path = marks if marks is not None else resource / "XC/Airfields.tsv"
        self.mark_source = Path(path)
        with self.mark_source.open() as f:
            for line in f:
                kind, x, y, u, v, width, _ = map(float, line.split())
                if kind == 0:
                    self.socks.append(sh.Point(*bng(x, y)))
                else:
                    self.strips.append(LegacyStrip(sh.LineString((bng(x, y), bng(u, v))), width, int(kind)))
        self.shed_tree = sh.STRtree(self.sheds)
        self.strip_tree = sh.STRtree([s.axis for s in self.strips])
        self.sock_tree = sh.STRtree(self.socks)

    def fixed_shed(self, shape):
        for j in self.shed_tree.query(shape, predicate="intersects"):
            if ratio(shape, self.sheds[j]) >= .14:
                return self.shed_ids[j]
        return None

    def mark_for(self, axis):
        for j in self.strip_tree.query(axis.buffer(50.)):
            if self.strips[j].coincides(axis):
                return self.strips[j]
        return None

    def marker_near(self, point, margin=24.):
        return bool(len(self.sock_tree.query(point, predicate="dwithin", distance=margin)))

    def can_add_building(self, name, feature):
        shape = feature["geometry"]
        matches = [label for label, scene in self.scenes.items() if scene.intersects(shape)]
        if not matches:
            return True, None
        old = self.fixed_shed(shape)
        if old is not None:
            return False, f"retained legacy ClubHouses structure {old}"
        # Lasham's hangar line, flight office, trailers and maintenance areas
        # have authored furniture between structures. Keep current scenery
        # across the site unless a known new outline is added explicitly.
        return False, f"retained authored {matches[0]} scene"


@dataclass
class Plan:
    label: str
    location: dict
    features: list
    strips: list
    tags: dict
    profile: str
    bounds: object
    runway: object
    safety: object
    built: object
    movement: object
    aprons: list
    exterior: object

    @property
    def active(self):
        return self.profile in ("club", "shared", "open")

    @property
    def place_only(self):
        return self.profile in ("shared", "historical", "unresolved", "legacy")

    def safe_detail(self, shape, *, ground_parking=False):
        if self.safety.intersects(shape) or self.built.buffer(.75).intersects(shape):
            return False
        if self.movement.intersects(shape):
            return False
        if ground_parking and self.profile == "open" and not any(
                r["geometry"].covers(shape) for r in self.aprons if r["surface"] in HARD):
            return False
        return self.location["search_extent"].covers(shape)


def live_width(strip):
    return strip["width_m"] if strip["width_m"] and 6. <= strip["width_m"] <= 132. else None


def runway_geom(strip, old=None, margin=0.):
    exact = strip["strip_geometry"]
    if exact is not None and exact.area > 0.:
        return exact.buffer(margin, join_style="mitre") if margin else exact
    axis = strip["geometry"]
    width = live_width(strip)
    if width is None and old is not None:
        width = old.width
    if width is None:
        return None
    return axis.buffer(width * .5 + margin, cap_style="flat", join_style="mitre")


def landing_envelope(strip, old=None):
    exact = runway_geom(strip, old)
    if exact is not None:
        return exact.buffer(7., cap_style="square", join_style="mitre")
    # The margin exists only to keep scenery away from an undefined flight
    # surface. It does not define a strip edge or control simulated landings.
    return strip["geometry"].buffer(23., cap_style="square", join_style="mitre")


def make_plan(db, loc, name, legacy):
    records = list(clubs.features(db, loc["id"]))
    row = db.execute("SELECT tags FROM feature WHERE uid=?", (loc["source_uid"],)).fetchone()
    tags = json.loads(row[0]) if row else {}
    profile = "club"
    if loc["source_uid"] is None:
        profile = "unresolved"
    elif tags.get("site_type") == "historical" or name in HISTORIC:
        profile = "historical"
    elif tags.get("site_type") == "open_ground" or name in OPEN_GROUND:
        profile = "open"
    elif name in SHARED or name.startswith(("RAF ", "RNS ")) or tags.get("landuse") == "military":
        profile = "shared"
    if legacy.maintained.covers(sh.Point(loc["easting"], loc["northing"])):
        profile = "legacy"
    strips = [{**s, "legacy": legacy.mark_for(s["geometry"])} for s in clubs.strips(db, loc["id"]) if not s["state"]]
    outlines = [p for s in strips if (p := runway_geom(s, s["legacy"])) is not None]
    surface = union(outlines)
    safety = union(landing_envelope(s, s["legacy"]) for s in strips)
    bounds = loc["geometry"] if loc["geometry_role"] == "boundary" else loc["search_extent"]
    aprons = [r for r in records if r["site_role"] == "apron" and r["geometry"].area > 0. and not r["state"]]
    movement = []
    for r in records:
        role, geometry = r["site_role"], r["geometry"]
        if r["state"]:
            continue
        if role in ("taxiway", "holding_position", "helipad"):
            movement.append(geometry.buffer(4. if role == "taxiway" else 8.))
    built = union(r["geometry"] for r in records if r["geometry_role"] == "footprint")
    exterior = loc["geometry"].boundary if loc["geometry_role"] == "boundary" else sh.GeometryCollection()
    return Plan(name, loc, records, strips, tags, profile, bounds, surface, safety, built, union(movement), aprons, exterior)


def candidate(building, plan, roof):
    role = building["site_role"]
    use = building["tags"]
    g = building["geometry"]
    if building["state"] or not g.is_valid or not 18. <= g.area <= 110000.:
        return False, "outside current usable building evidence"
    if use.get("building") in ("roof", "construction", "ruins") or use.get("disused") == "yes":
        return False, "open, incomplete or disused building"
    if plan.profile in ("unresolved", "legacy"):
        return False, "no matched building input or authored scene retained"
    if plan.profile == "historical":
        if role in ("control_tower", "clubhouse") and (use.get("name") or use.get("historic")):
            return True, "mapped surviving historical structure"
        return False, "retained existing landscape at former gliding site"
    if role in PRIMARY:
        return True, "explicit building use"
    if plan.profile == "shared":
        return False, "shared airport, selected explicit aviation buildings only"
    if role == "candidate_clubhouse" and building["confidence"] >= .72:
        return True, "documentary use with footprint fit"
    if role == "candidate_hangar" and building["confidence"] >= .61:
        if roof and (roof["p90_m"] >= 2.6 and roof["median_m"] >= 1.8):
            return True, "inferred use with supported roof returns"
        if building["confidence"] >= .65 and g.area >= 145.:
            return True, "inferred aviation use with substantial footprint"
    return False, "general site fabric retained"
