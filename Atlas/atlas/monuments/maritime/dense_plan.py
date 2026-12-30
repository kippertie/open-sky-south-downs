"""Illustrative marina occupancy with reserved berth access and fixed clearances."""

from __future__ import annotations

from collections import Counter, defaultdict
from dataclasses import dataclass
from math import cos, floor, pi, sin, tau
import zlib

import numpy as np
import shapely as sh

from .dense_geometry import (
    MIN_SIDE_LENGTH, angle_agreement, attached_fingers, finger_pairs, oriented, plus, rails_for, scale,
)
from .domain import DANGEROUS_TYPES, GUARDS, LEGACY, STRUCTURES
from .placement import Occupied, boat, protected


HULL_MARGIN = .82
WATER_MARGIN = .86
APPROACH_MARGIN = .4
MAX_EXTRAS = 22000
SITE_LIMIT = 950
BERTH_SIDE = "along mapped marina structure"
BERTH_GAP = "between mapped marina fingers"
BERTH_FINGER = "along mapped berth finger"
FINGER_METHODS = {BERTH_GAP, BERTH_FINGER}
CANDIDATE_FIELDS = (
    "id", "uid", "feature_id", "context_id", "water_source_id", "method", "craft_class", "mooring_class",
    "easting", "northing", "heading_rad", "heading_evidence", "length_m", "beam_m", "water_kind",
    "water_clearance_m", "foreshore_clearance_m", "confidence", "priority", "geometry",
)
PIERS = frozenset(("pier", "pontoon", "jetty", "quay"))


@dataclass(frozen=True)
class Request:
    center: tuple[float, float]
    heading: float
    length: float
    beam: float
    craft: str
    hull: object
    booking: object
    routes: tuple


@dataclass(frozen=True)
class Slot:
    site: object
    anchor: object
    token: str
    method: str
    requests: tuple[Request, ...]
    rank: int


@dataclass(frozen=True)
class Accepted:
    slot: Slot
    request: Request
    approach: object
    support: object

    def row(self, ident, source_ids):
        s, q = self.slot, self.request
        evidence = {
            BERTH_GAP: "axis of the wet gap between paired mapped fingers",
            BERTH_FINGER: "axis of a mapped finger attached to a transverse walkway in a repeated row",
            BERTH_SIDE: "local mapped dock edge with an open fairway",
        }[s.method]
        return (
            ident, f"{s.anchor.uid}/dense/{s.token}", s.anchor.id, s.site.id,
            source_ids[self.support.source], s.method, q.craft, "finger" if s.method in FINGER_METHODS else "alongside",
            round(q.center[0], 3), round(q.center[1], 3), q.heading % tau, evidence, q.length, q.beam,
            self.support.kind, self.support.boundary_clearance_m, self.support.foreshore_clearance_m,
            .82 if s.method == BERTH_GAP else .78 if s.method == BERTH_FINGER
            else .76 if s.anchor.floating or s.anchor.kind == "pontoon" else .68,
            max(s.anchor.priority, s.site.priority), q.hull,
        )


def seeded(token):
    return zlib.crc32(token.encode())


def viable_anchor(f):
    return (f.kind in PIERS and f.geometry_role in {"axis", "area"} and f.status == "mapped"
            and not f.legacy_scene and f.priority > 0 and f.craft_class not in DANGEROUS_TYPES
            and f.mooring_class not in {"commercial", "swing"}
            and (f.foreshore_fraction or 0.) <= .72 and (f.wet_fraction or 0.) >= .10)


def sizes(anchor, site, token, maximum, width=None):
    roll = seeded(token)
    known = anchor.craft_class if anchor.craft_class in {"sailing", "motor"} else site.craft_class
    craft = known if known in {"sailing", "motor"} else (
        "sailing" if roll % 100 < 69 else "motor"
    )
    lower, upper = (6.35, 10.0) if craft == "sailing" else (5.55, 8.9)
    typical = lower + (upper - lower) * ((roll >> 9) % 100) / 99.
    limit = anchor.vessel_limit_m
    maximum = min(maximum, .90 * limit) if limit else maximum
    lengths = (min(typical, maximum), min(typical * .88, maximum), min(5.35, maximum))
    output = []
    for length in lengths:
        if length < 4.20:
            continue
        beam = min(3.08, (.265 if craft == "sailing" else .30) * length + .28)
        if width is not None:
            beam = min(beam, width - 1.68)
        if beam < 1.52 or beam < .22 * length:
            continue
        value = (craft, round(length, 2), round(beam, 2))
        if value not in output:
            output.append(value)
    return output


def reserved_approaches(exit_point, fairway_center, tangent, length, beam, seed):
    """Connect the berth to a continuous, shared manoeuvring lane."""
    radius = max(3.7, min(5.2, 1.1 + .43 * length))
    reach = max(7.9, .96 * length)
    connector = sh.LineString((exit_point, fairway_center)).buffer(.55 * beam + .44, quad_segs=3)
    turn = sh.Point(*fairway_center).buffer(radius, quad_segs=5)
    branches = []
    for side in (1, -1) if seed % 2 else (-1, 1):
        line = sh.LineString((fairway_center, plus(fairway_center, scale(tangent, reach * side))))
        arm = line.buffer(radius, quad_segs=5)
        branches.append(sh.union_all((connector, turn, arm)))
    return tuple(branches)


def as_request(center, angle, length, beam, craft, approaches):
    center = (round(center[0], 3), round(center[1], 3))
    shape = boat(*center, angle % tau, length, beam)
    return Request(center, angle % tau, length, beam, craft, shape,
                   shape.buffer(HULL_MARGIN, quad_segs=3), approaches)


def original_booking(row, base_features):
    if row["mooring_class"] == "swing":
        length = row["length_m"]
        if row["method"] == "mapped swing mooring":
            source = base_features[row["feature_id"]]
            return source.point.buffer(length + min(1.7, .19 * length) + .4, quad_segs=9)
        if row["method"] == "within mapped mooring area":
            return sh.Point(row["easting"], row["northing"]).buffer(.7 * length + .9, quad_segs=6)
    return row["geometry"].buffer(HULL_MARGIN, quad_segs=3)


class DensePlanner:
    def __init__(self, features, original, water):
        self.features = features
        self.by_id = {f.id: f for f in features}
        self.water = water
        self.original = original
        self.original_booking = [original_booking(row, self.by_id) for row in original]
        self.old_tree = sh.STRtree(self.original_booking)
        self.old_for_site = defaultdict(list)
        for i, row in enumerate(original):
            self.old_for_site[row["context_id"]].append(i)
        self.body_bookings = Occupied()
        self.approaches = Occupied()
        self.prior_access = {}
        self.guards = [
            g for f in features if f.alias is None and f.status != "inactive" and f.kind in STRUCTURES | GUARDS
            if (g := protected(f)) is not None and not g.is_empty
        ] + list(LEGACY.values())
        self.fixed_tree = sh.STRtree(self.guards)
        self.stats = Counter()
        self.site_area = {}
        self.site_audit = []

    def fixed_blocked(self, shape):
        return self.fixed_tree.query(shape, predicate="intersects").size > 0

    def obstructed(self, shape):
        return self.fixed_blocked(shape) or self.old_tree.query(shape, predicate="intersects").size > 0

    def site_roster(self):
        sites = [f for f in self.features
                 if f.kind == "marina" and f.status == "mapped" and f.geometry_role == "area"
                 and f.priority > 0 and f.alias is None and f.legacy_scene is None
                 and f.craft_class not in DANGEROUS_TYPES and f.mooring_class != "commercial"
                 and 280. <= f.geometry.area <= 2e6]
        if not sites:
            return []
        geometries = [s.geometry for s in sites]
        index = sh.STRtree(geometries)
        enabled_sites = {s.id for s in sites}
        anchors = defaultdict(list)
        for f in self.features:
            if f.alias is not None or not viable_anchor(f):
                continue
            if f.context is not None and f.context.id not in enabled_sites:
                continue
            if f.context is not None:
                site = f.context
            else:
                indices = index.query(f.point, predicate="covered_by")
                if len(indices) != 1:
                    continue
                site = sites[indices[0]]
            anchors[site.id].append(f)
        ordered = []
        for site in sites:
            attached = anchors[site.id]
            if attached:
                run = sum(min(600., f.geometry_length_m or f.mapped_length_m or 0.) for f in attached)
                order = (-int(site.priority == 4), -run, -site.geometry.area, site.uid)
                ordered.append((order, site, sorted(attached, key=lambda f: f.uid)))
        return [(site, own) for _, site, own in sorted(ordered)]

    def gap_orientation(self, gap):
        fwd = (cos(gap.angle), sin(gap.angle))
        # The middle must really be water between these finger faces, even when
        # a matched nonadjacent pair also has an intervening centreline.
        inner = sh.LineString((
            plus(gap.start, scale(fwd, .20 * gap.length)),
            plus(gap.start, scale(fwd, .80 * gap.length)),
        )).buffer(min(1.7, .24 * gap.free), quad_segs=3)
        if self.fixed_blocked(inner):
            return None

        close = []
        for tip, u in ((gap.start, scale(fwd, -1.)), (gap.end, fwd)):
            gate = sh.LineString((plus(tip, scale(u, -.75)), plus(tip, scale(u, 4.15))))
            # Do not confuse a nearby parallel finger with the transverse
            # attachment at the closed end. The centre ray is narrow.
            close.append(self.fixed_blocked(gate.buffer(.7, quad_segs=3)))
        if close == [True, False]:
            return gap.start, gap.end, fwd
        if close == [False, True]:
            return gap.end, gap.start, scale(fwd, -1.)
        return None

    def gap_slots(self, site, rails):
        slots = []
        groups = []
        for gap in finger_pairs(rails):
            self.stats["geometric_finger_pair"] += 1
            orientation = self.gap_orientation(gap)
            if orientation is None:
                self.stats["pair_without_single_open_end"] += 1
                continue
            base, mouth, direction = orientation
            inward = scale(direction, -1.)
            cross = (-direction[1], direction[0])
            # Limit a bay to one vessel unless it is genuinely wide enough
            # for two separately boardable lanes at the original clearance.
            lanes = (-1, 1) if gap.free >= 9.65 else (0,)
            token = f"{gap.a.token}/{gap.b.token}"
            roll = seeded(site.uid + token)
            length_limit = min(10.4, gap.length - 1.88)
            for lane in lanes:
                name = f"paired/{token}/{lane}"
                requests = []
                for craft, length, beam in sizes(gap.feature, site, name, length_limit, gap.free):
                    # Nearby the boarding edge while leaving a berth clear on
                    # the side opposite. Try the exact centre if the offset fails.
                    extent = max(0., .5 * gap.free - .5 * beam - 1.)
                    preferred = lane or (1 if roll % 2 else -1)
                    offsets = (preferred * min(3.9, extent),) if lane else (
                        preferred * min(.96, extent), 0.
                    )
                    for offset in dict.fromkeys(offsets):
                        for fore_shift in (0., .68):
                            center = plus(plus(base, scale(direction, 1.34 + .5 * length + fore_shift)),
                                          scale(cross, offset))
                            angle = np.arctan2(direction[1], direction[0]) + (pi if roll % 7 == 0 else 0.)
                            lead = plus(center, scale(direction, .40 * length))
                            exit_mouth = plus(mouth, scale(cross, offset))
                            radius = max(3.7, min(5.2, 1.1 + .43 * length))
                            approaches = tuple(
                                route for setback in (1.45, 3.65)
                                for route in reserved_approaches(
                                    lead, plus(exit_mouth, scale(direction, radius + setback)),
                                    cross, length, beam, roll,
                                )
                            )
                            requests.append(as_request(center, angle, length, beam, craft, approaches))
                if requests:
                    slots.append(Slot(site, gap.feature, name, BERTH_GAP, tuple(requests), seeded(name)))
                    # Suppress incompatible alongside placements against the
                    # closed edge of a charted row of finger berths.
                    groups.append(sh.LineString((base, plus(base, scale(inward, 4.)))).buffer(4.25))
        return slots, groups

    def single_finger_slots(self, site, fingers):
        slots, groups = [], []
        for f in fingers:
            rail = f.rail
            direction = f.u
            normal = (-direction[1], direction[0])
            for side in rail.sides:
                token = f"finger/{rail.token}/{side}"
                roll = seeded(site.uid + token)
                requests = []
                toward_water = scale(rail.v, side)
                for craft, length, beam in sizes(rail.feature, site, token, rail.length - 1.9):
                    angle = np.arctan2(direction[1], direction[0]) + (pi if roll % 7 == 0 else 0.)
                    for offset in (1.03, 1.47):
                        shift = scale(toward_water, rail.protection + .5 * beam + offset)
                        center = plus(plus(f.base, scale(direction, 1.37 + .5 * length)), shift)
                        mouth = plus(f.tip, shift)
                        lead = plus(center, scale(direction, .4 * length))
                        radius = max(3.7, min(5.2, 1.1 + .43 * length))
                        approaches = tuple(
                            route for setback in (1.45, 3.65)
                            for route in reserved_approaches(
                                lead, plus(mouth, scale(direction, radius + setback)),
                                normal, length, beam, roll,
                            )
                        )
                        requests.append(as_request(center, angle, length, beam, craft, approaches))
                if requests:
                    slots.append(Slot(site, rail.feature, token, BERTH_FINGER, tuple(requests), seeded(token)))
            groups.append(sh.LineString((f.base, plus(f.base, scale(direction, -4.)))).buffer(3.0))
        return slots, groups

    def quay_slots(self, site, rails, groups):
        if not rails:
            return []
        protected_fingers = sh.STRtree(groups) if groups else None
        output = []
        for rail in rails:
            if not MIN_SIDE_LENGTH <= rail.length <= 620.:
                continue
            # Quays serve as tie-up evidence only inside a mapped area marina
            # and require either a mapped small-craft use or neighbouring pontoons.
            if rail.feature.kind == "quay" and (
                rail.feature.mooring_class != "alongside" and len(rails) < 6
            ):
                continue
            runs = max(1, floor((rail.length - 4.6) / 10.6))
            pitch = (rail.length - 3.5) / runs
            for side in rail.sides:
                offset_u = scale(rail.v, side)
                for n in range(runs):
                    token = f"side/{rail.token}/{side}/{n}"
                    roll = seeded(site.uid + token)
                    middle = 1.75 + pitch * (n + .5)
                    requests = []
                    for craft, length, beam in sizes(rail.feature, site, token, min(10.45, pitch - 2.05)):
                        for phase in (0., .21, -.21):
                            offset = middle + phase * pitch
                            if not .5 * length + 1.65 <= offset <= rail.length - .5 * length - 1.65:
                                continue
                            p = rail.point(offset)
                            if protected_fingers is not None and protected_fingers.query(
                                    sh.Point(*p), predicate="intersects").size:
                                continue
                            for clearance in (1.02, 1.45):
                                center = plus(p, scale(offset_u, rail.protection + .5 * beam + clearance))
                                lead = plus(center, scale(offset_u, .4 * beam))
                                radius = max(3.7, min(5.2, 1.1 + .43 * length))
                                lane = plus(center, scale(offset_u, .5 * beam + radius + 1.4))
                                approaches = reserved_approaches(lead, lane, rail.u, length, beam, roll)
                                heading = rail.heading + (pi if roll % 3 == 0 else 0.)
                                requests.append(as_request(center, heading, length, beam, craft, approaches))
                    if requests:
                        output.append(Slot(site, rail.feature, token, BERTH_SIDE, tuple(requests), seeded(token)))
        return output

    def environment(self, slot, q):
        site = self.site_area[slot.site.id]
        if not site.covers(q.hull) or self.fixed_blocked(q.booking):
            self.stats["structure_or_nonmarina"] += 1
            return None
        support = self.water.under(q.hull, guard=WATER_MARGIN)
        if support is None:
            self.stats["water_or_foreshore"] += 1
            return None
        return support

    def qualify(self, slot):
        """Determine fitting offers against only map constraints and the operational layout."""
        baseline = set()
        available = []
        for q in slot.requests:
            support = self.environment(slot, q)
            if support is None:
                continue
            other = self.old_tree.query(q.booking, predicate="intersects")
            if other.size:
                baseline.update(map(int, other))
                continue
            if not self.approaches.clear(q.booking):
                self.stats["operational_access_lane"] += 1
                continue
            for route in q.routes:
                if self.obstructed(route):
                    continue
                evidence = self.water.under(route, guard=APPROACH_MARGIN)
                if evidence is not None and evidence.kind == support.kind:
                    available.append(Accepted(slot, q, route, support))
                    break
            else:
                self.stats["no_contiguous_wet_exit"] += 1
            if len(available) >= 4:
                break
        return available, baseline

    def protect_prior_access(self, site, rails):
        """Protect a traced wet exit where an existing boat already has a clear one."""
        if not rails or not self.old_for_site[site.id]:
            return
        index = sh.STRtree([r.line for r in rails])
        for i in self.old_for_site[site.id]:
            row = self.original[i]
            if row["mooring_class"] == "swing":
                continue
            center = (row["easting"], row["northing"])
            location = sh.Point(*center)
            length, beam, heading = row["length_m"], row["beam_m"], row["heading_rad"]
            tangent = (cos(heading), sin(heading))
            radius = max(3.7, min(5.2, 1.1 + .43 * length))
            available = [
                rails[j] for j in index.query(location, predicate="dwithin", distance=8.5)
                if angle_agreement(heading, rails[j].heading) >= .93
            ]
            guesses = []
            if available:
                rail = min(available, key=lambda r: (r.feature.id != row["feature_id"], r.line.distance(location), r.token))
                foot = rail.line.interpolate(rail.line.project(location))
                outward, distance = oriented((foot.x, foot.y), center)
                if distance > .7:
                    guesses.append((plus(center, scale(outward, .4 * beam)),
                                    plus(center, scale(outward, .5 * beam + radius + 1.4)), tangent))
            if row["method"] == "mapped berth" or row["mooring_class"] in {"stern_to", "finger"}:
                normal = (-tangent[1], tangent[0])
                for side in (1, -1):
                    outward = scale(tangent, side)
                    guesses.append((plus(center, scale(outward, .40 * length)),
                                    plus(center, scale(outward, .5 * length + radius + 2.1)), normal))
            tested = False
            for lead, lane, tangent_axis in guesses:
                for route in reserved_approaches(lead, lane, tangent_axis, length, beam, seeded(row["uid"])):
                    if self.fixed_blocked(route):
                        continue
                    collisions = self.old_tree.query(route, predicate="intersects")
                    if any(j != i for j in collisions):
                        continue
                    wet = self.water.under(route, guard=APPROACH_MARGIN)
                    if wet is not None and wet.kind == row["water_kind"]:
                        self.approaches.add(route)
                        self.prior_access[row["id"]] = route
                        tested = True
                        break
                if tested:
                    break

    def qualify_groups(self, groups):
        ready = defaultdict(list)
        existing = defaultdict(set)
        position = Occupied(size=12.)
        for group in groups:
            for slot in sorted(group, key=lambda item: (item.rank, item.token)):
                family = "finger" if slot.method in FINGER_METHODS else "alongside"
                options, old = self.qualify(slot)
                if not options:
                    existing[family].update(old)
                    continue
                probe = sh.Point(*options[0].request.center).buffer(1.18, quad_segs=2)
                if not position.clear(probe):
                    self.stats["overlapping_berth_centres"] += 1
                    continue
                position.add(probe)
                ready[family].append(options)
        return ready, existing

    def accept_groups(self, ready, existing, cap):
        result = []
        quotas = {}
        for family, fill in (("finger", .76), ("alongside", .68)):
            qualified = ready[family]
            baseline = len(existing[family])
            occupancy = max(0, round(fill * (len(qualified) + baseline)) - baseline)
            quotas[family] = min(cap - len(result), occupancy)
            accepted = 0
            for options in qualified:
                if accepted >= quotas[family]:
                    break
                for offer in options:
                    q, route = offer.request, offer.approach
                    if (self.body_bookings.clear(q.booking) and self.approaches.clear(q.booking)
                            and self.body_bookings.clear(route)):
                        self.body_bookings.add(q.booking)
                        self.approaches.add(route)
                        result.append(offer)
                        accepted += 1
                        break
                    self.stats["extra_booking_or_reserved_approach"] += 1
        return result, quotas

    def plan(self, cap=MAX_EXTRAS, windows=()):
        all_boats = []
        prepared = []
        for site, anchors in self.site_roster():
            if windows and not any(window.intersects(site.geometry) for window in windows):
                continue
            self.site_area[site.id] = site.geometry.buffer(.42, quad_segs=4)
            rails = [rail for feature in anchors for rail in rails_for(feature)
                     if site.geometry.distance(rail.line) <= 2.8]
            if rails:
                prepared.append((site, anchors, rails))
                self.protect_prior_access(site, rails)
        self.stats["mapped_marinas_with_candidate_structure"] = len(prepared)
        self.stats["opportunistic_operational_approaches_reserved"] = len(self.prior_access)
        for site_number, (site, anchors, rails) in enumerate(prepared, 1):
            remaining = min(SITE_LIMIT, cap - len(all_boats))
            if remaining <= 0:
                break
            fingers, finger_starts = self.gap_slots(site, rails)
            attached = attached_fingers(rails)
            singles, single_starts = self.single_finger_slots(site, attached)
            finger_tokens = {f.rail.token for f in attached}
            along_rails = [rail for rail in rails if rail.token not in finger_tokens]
            along = self.quay_slots(site, along_rails, finger_starts + single_starts)
            if not fingers and not singles and not along:
                continue
            ready, existing = self.qualify_groups((fingers, singles, along))
            local, quotas = self.accept_groups(ready, existing, remaining)
            all_boats.extend(local)
            site_audit = {
                "uid": site.uid, "context_id": site.id, "easting": site.easting, "northing": site.northing,
                "area_m2": round(site.geometry.area), "anchors": len(anchors), "rails": len(rails),
                "potential_paired_finger_slots": len(fingers), "potential_single_finger_slots": len(singles),
                "potential_alongside_slots": len(along),
                "distinct_open_slots_with_clear_water_and_approach": {k: len(v) for k, v in ready.items()},
                "existing_bookings_at_qualified_slot": {k: len(v) for k, v in existing.items()},
                "planned_additions_target": quotas,
                "accepted": dict(Counter(p.slot.method for p in local)),
            }
            self.site_audit.append(site_audit)
            if site_number % 25 == 0:
                print(f"{site_number}/{len(prepared)} marinas, {len(all_boats)} extra boats", flush=True)
        return all_boats
