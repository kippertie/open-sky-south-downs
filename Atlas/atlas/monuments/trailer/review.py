"""Reviewed 1 m survey windows where repeated glider trailer shapes are clear."""

from __future__ import annotations

from dataclasses import dataclass
from math import cos, radians, sin

import shapely as sh

from .detect import angle_delta


@dataclass(frozen=True)
class Window:
    name: str
    bounds: tuple
    cap: int
    note: str
    anchors: int = 1
    min_score: float = .82
    angle_deviation_deg: float = 14.7
    maximum_gap_m: float = 13.


REVIEWED = {
    "Aboyne": (
        Window("east clubhouse parking", (348982., 798381., 349012., 798413.), 3,
               "Three detached narrow returns angled consistently beside the club."),
    ),
    "Aston Down": (
        Window("hangar-side parking", (390953., 201500., 390976., 201555.), 4,
               "Flanking clear lanes and narrow stepped bodies distinguish the stronger returns beside the hangar group.",
               min_score=.855),
    ),
    "Camphill": (
        Window("long compound parking line", (418273., 378537., 418376., 378583.), 7,
               "Discrete pitched trailer silhouettes form a long diagonal line outside the movement area."),
    ),
    "Currock Hill": (
        Window("north compound row", (410258., 559961., 410285., 559983.), 3,
               "Two isolated narrow bodies and their aligned neighbour. Wider clustered returns to the south are withheld."),
    ),
    "Gransden Lodge": (
        Window("western parallel parking row", (529128., 255806., 529158., 255869.), 6,
               "Longitudinally isolated returns repeat at regular intervals along the edge of the facility."),
    ),
    "Long Mynd": (
        Window("compound edge row", (340332., 291402., 340382., 291469.), 6,
               "Two individually resolved roofs and a parallel narrow parking line beside the club."),
    ),
    "North Hill": (
        Window("main surveyed trailer row", (310655., 106630., 310771., 106701.), 8,
               "A large group of discrete parallel narrow bodies. Only a portion of the observed row is depicted.",
               anchors=2),
    ),
    "Pocklington": (
        Window("gliding compound trailer row", (479443., 448101., 479524., 448152.), 6,
               "The elongated bodies share a common orientation, supported by isolated returns along the line."),
    ),
    "Portmoak": (
        Window("southern hangar-side parking", (317901., 700195., 317980., 700215.), 6,
               "Survey resolves individual roof bodies south of the two documented linear hangars.", anchors=2),
        Window("south-east separated storage positions", (318015., 700197., 318076., 700220.), 4,
               "Distinct roughly north-south narrow bodies separated across the second storage line.", anchors=2),
    ),
    "Rufforth": (
        Window("western surveyed row", (453275., 449938., 453315., 449973.), 5,
               "Isolated diagonal bodies recur with clear spacing. Wider ambiguous returns are omitted.",
               min_score=.85),
    ),
    "Seighford": (
        Window("compound diagonal parking row", (385951., 325523., 386019., 325581.), 6,
               "Repeated individual high points and narrow low outlines follow the same northwest-southeast axis."),
    ),
    "Sutton Bank": (
        Window("south-side surveyed bays", (451723., 481893., 451778., 481945.), 4,
               "A resolved end body and repeated aligned narrow plots by the club area. The bank line to the east is omitted."),
    ),
    "Talgarth": (
        Window("trailer parking beside the access compound", (317324., 231919., 317355., 231944.), 3,
               "The detailed paired surface shows separated oblong bodies by the documented trailer area. Long unbroken returns elsewhere in the field are withheld.",
               anchors=0, min_score=.77, angle_deviation_deg=21., maximum_gap_m=14.),
    ),
    "Wormingford": (
        Window("western strip of stored trailers", (592721., 230979., 592747., 231044.), 6,
               "A series of close, detached narrow bodies lies along a measured straight parking line.", anchors=2),
    ),
}


def membership(body, region):
    return region.covers(sh.Point(body.x, body.y)) and body.score >= .72


def choose_rows(candidates, rule):
    bounds = sh.box(*rule.bounds)
    pool = [p for p in candidates if membership(p, bounds) and p.score >= rule.min_score and
            p.beyond_ends_clearance >= (.48 if rule.anchors else .52)]
    if not pool:
        return []
    local = []
    for core in pool:
        ca, sa = cos(core.angle), sin(core.angle)
        strip = []
        for candidate in pool:
            dx, dy = candidate.x - core.x, candidate.y - core.y
            u = dx * ca + dy * sa
            v = dy * ca - dx * sa
            if abs(u) <= 4.6 and angle_delta(core.angle, candidate.angle) <= radians(rule.angle_deviation_deg):
                strip.append((v, candidate))
        strip.sort(key=lambda val: val[0])
        # Leave observed breaks in the row instead of bridging to another
        # parking area. A moderate break can cover an empty parking bay.
        chunks = []
        for item in strip:
            if not chunks or item[0] - chunks[-1][-1][0] > rule.maximum_gap_m:
                chunks.append([])
            chunks[-1].append(item)
        for group in chunks:
            if len(group) < 2:
                continue
            for n in range(min(len(group), rule.cap), 1, -1):
                valid = []
                for j in range(len(group) - n + 1):
                    run = [body for _, body in group[j:j + n]]
                    independent = sum(b.method == "separate elongated elevation component" for b in run)
                    if independent < rule.anchors:
                        continue
                    if any(a.polygon(.22).intersects(b.polygon(.22)) for i, a in enumerate(run) for b in run[i + 1:]):
                        continue
                    grade = sum(b.score + (.13 if b.method == "separate elongated elevation component" else 0.) for b in run)
                    valid.append((grade, run))
                if valid:
                    local.extend(valid)
                    break
    if not local:
        return []
    return max(local, key=lambda v: v[0])[1]
