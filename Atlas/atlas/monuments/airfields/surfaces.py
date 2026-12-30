"""Near-only airfield paint, foliage clearances and mapped perimeter details."""

from math import atan2, ceil

import shapely as sh

from .. import fabric, members
from ..model import CLOSE, RENDER, TAR, TREE, ZINC, between, lens, polygons, tone, tri, z
from .ground import cell_floor, in_core
from .roofs import Axes, metres
from .selection import HARD, runway_geom, union


PAINT = (216, 214, 198)
PALE_GRASS = (191, 185, 151)
WOOD = (133, 123, 101)
FENCE_WIRE = (120, 123, 115)
STEEL = (154, 157, 151)
APRON_EDGE = {
    "gravel": (157, 151, 134),
    "concrete": (164, 162, 151),
    "asphalt": (113, 116, 113),
    "grooved_asphalt": (113, 116, 113),
}


def line_parts(g):
    for part in sh.get_parts(g):
        if not part.is_empty:
            if part.geom_type == "LineString":
                yield part
            elif part.geom_type in ("GeometryCollection", "MultiLineString"):
                yield from line_parts(part)


def slope_limited(ground, x, y, alt_mesh):
    return max(abs(alt_mesh(x, y, spacing) - ground.mesh(x, y)) for spacing in (5., 10.)) < .125


def coarse_slope(ground, x, y, step):
    p, q = cell_floor(x, y)
    x0 = p + ((x - p) // step) * step
    y0 = q + ((y - q) // step) * step
    u, v = (x - x0) / step, (y - y0) / step
    a, b, c, d = (ground.node(e, n, p, q, ground.page_owner(p, q) is not None) for e, n in (
        (x0, y0), (x0 + step, y0), (x0, y0 + step), (x0 + step, y0 + step)))
    if u + v <= 1.:
        return a + u * (b - a) + v * (c - a)
    return d + (1. - u) * (c - d) + (1. - v) * (b - d)


def ground_mesh_clear(ground, poly):
    p = poly.representative_point()
    key = cell_floor(p.x, p.y)
    # Core seams and estuary surfaces have additional renderer-owned
    # transitions. Use the existing ground there.
    if in_core(p.x, p.y) or not ground.has_node_ground(p.x, p.y):
        return False
    return all(slope_limited(ground, x, y, lambda e, n, s: coarse_slope(ground, e, n, s))
               for x, y in (*poly.exterior.coords, (p.x, p.y)) if cell_floor(x, y) == key)


def draw_skin(model, ground, polygon, rgb, tile=RENDER, lift=.10):
    """Clip a skin to the terrain triangles before lifting it above the mesh."""
    n = 0
    for shape in polygons(polygon):
        if shape.area < .03 or not ground_mesh_clear(ground, shape):
            continue
        west, south, east, north = shape.bounds
        p, q = cell_floor(west, south)
        while q < north:
            yhigh = min(q + 600., north)
            p = cell_floor(west, south)[0]
            while p < east:
                xhigh = min(p + 600., east)
                step = 2.5 if ground.page_owner(p, q) is not None else 10.
                x0 = p + ((max(west, p) - p) // step) * step
                y0 = q + ((max(south, q) - q) // step) * step
                for y_index in range(max(0, ceil((yhigh - y0) / step))):
                    y = y0 + y_index * step
                    for x_index in range(max(0, ceil((xhigh - x0) / step))):
                        x = x0 + x_index * step
                        a, b, c, d = (x, y), (x + step, y), (x, y + step), (x + step, y + step)
                        if not shape.intersects(sh.box(x, y, x + step, y + step)):
                            continue
                        for face in (sh.Polygon((a, b, c)), sh.Polygon((d, c, b))):
                            for piece in polygons(shape.intersection(face)):
                                if piece.area < .025:
                                    continue
                                for xyz in tri(piece):
                                    if sh.Polygon(xyz).area >= .009:
                                        model.face([z(xy, ground.mesh(*xy) + lift) for xy in xyz], rgb, tile, CLOSE, scale=4.1)
                                        n += 1
                p += 600.
            q += 600.
    return n


def tree_clear(model, ground, shape):
    if shape is None or shape.is_empty or shape.area > 240000.:
        return 0
    count = 0
    for strip in polygons(shape):
        if strip.area < 110.:
            continue
        axis = Axes.from_polygon(strip)
        along_n = ceil(axis.length / 54.)
        cross_n = max(1, ceil(axis.width / 16.))
        pitch = axis.length / along_n
        gauge = axis.width / cross_n
        for j in range(along_n):
            for k in range(cross_n):
                u = (j + .5) * pitch - axis.length * .5
                v = (k + .5) * gauge - axis.width * .5
                shape = axis.polygon(u - .5 * pitch, v - .5 * gauge, u + .5 * pitch, v + .5 * gauge)
                shared = strip.intersection(shape).area
                if shared < .87 * pitch * gauge:
                    continue
                x, y = axis.point(u, v)
                base = ground.mesh(x, y)
                # No contact, and no whole-airfield mask. Keep trees on the
                # true roadside and around any irregular apron edges.
                model.mask(x, y, axis.angle, pitch + .05, gauge + .05, base - 5., base + 7., TREE)
                count += 1
    return count


def centreline_clear(model, ground, path, boundary, buildings):
    width = 9.6
    segments = list(path.segmentize(42.).coords)
    building_buffer = buildings.buffer(1.8)
    n = 0
    for a, b in zip(segments, segments[1:]):
        extent = lens(a, b)
        if extent <= 2.:
            continue
        centre = between(a, b, .5)
        angle = atan2(b[1] - a[1], b[0] - a[0])
        clearing = sh.Polygon(fabric.quad(centre, angle, extent, width))
        if clearing.intersects(building_buffer) or clearing.intersection(boundary).area < .91 * clearing.area:
            continue
        earth = ground.mesh(*centre)
        model.mask(*centre, angle, extent, width, earth - 5., earth + 7., TREE)
        n += 1
    return n


def threshold_paint(model, plan, ground, strip):
    actual_width = strip["width_m"]
    if strip["legacy"] or not actual_width or not 12. <= actual_width <= 62.:
        return 0
    if strip["surface"] not in ("grass", "gravel", *HARD):
        return 0
    axis = strip["geometry"]
    if not 240. <= axis.length <= 1600. or axis.hausdorff_distance(sh.LineString((axis.coords[0], axis.coords[-1]))) > 2.5:
        return 0
    exact = runway_geom(strip)
    if exact is None or plan.built.buffer(2.).intersects(exact):
        return 0
    path = sh.LineString((axis.coords[0], axis.coords[-1]))
    axis_basis = Axes(*path.interpolate(.5, normalized=True).coords[0],
                      atan2(path.coords[-1][1] - path.coords[0][1], path.coords[-1][0] - path.coords[0][0]),
                      path.length, actual_width)
    # A short recreation of conventional edge cues confined to mapped
    # width. Only named marking geometry yields a measured paint position.
    if strip["surface"] != "grass":
        return 0
    count = 0
    extent = 5.0
    for end in (-1., 1.):
        u = end * (axis_basis.length * .5 - 5.4)
        for side in (-1., 1.):
            v = side * (actual_width * .5 - 1.4)
            board = axis_basis.polygon(u - extent * .5, v - .42, u + extent * .5, v + .42)
            if exact.covers(board):
                count += draw_skin(model, ground, board, PALE_GRASS, lift=.105)
    return count


def apron_rims(model, plan, ground):
    counts = []
    for apron in plan.aprons:
        material = apron["surface"]
        if material not in HARD and material != "gravel":
            continue
        shape = apron["geometry"]
        if not 35. <= shape.area <= 13000.:
            continue
        closed = shape.difference(plan.safety.union(plan.built.buffer(.45)))
        rgb = APRON_EDGE.get(material, (147, 147, 139))
        triangles = 0
        for p in polygons(closed):
            # A thin true perimeter of a compact apron, not a replacement
            # texture over the imagery. Follow original edges only.
            ribbon = p.difference(p.buffer(-.54))
            edges = shape.boundary.buffer(.57).intersection(ribbon)
            for edge in polygons(edges):
                triangles += draw_skin(model, ground, edge, rgb, lift=.114)
        if triangles:
            counts.append({"uid": apron["uid"], "triangles": triangles, "ground_mark": "mapped apron edge"})
    return counts


def add_surface_evidence(model, ground, plan, rendered_buildings):
    rows = []
    if plan.profile in ("legacy", "historical", "unresolved"):
        return rows
    for strip in plan.strips:
        shape = runway_geom(strip)
        direct = shape is not None
        evidence = strip["width_source"] or ("mapped BNG polygon" if strip["strip_geometry"] is not None else None)
        if shape is None:
            cue = strip["geometry"]
            if plan.profile != "club" or plan.location["geometry_role"] != "boundary" or not 180. <= cue.length <= 1850.:
                continue
            # The actual centerline supports a narrow vegetation clearance
            # on fields with no published strip width. The physical region
            # stays considerably narrower than our scenery safety guard.
            if strip["evidence"] != "mapped centreline" and strip["tags"].get("aeroway") != "runway":
                continue
            evidence = "narrow vegetation clearance centered on mapped strip"
        if rendered_buildings and strip["geometry"].distance(union(rendered_buildings)) > 2200.:
            continue
        if direct:
            removed = shape.difference(plan.built.buffer(1.6))
            masks = tree_clear(model, ground, removed)
        else:
            masks = centreline_clear(model, ground, strip["geometry"], plan.bounds, plan.built)
        tris = threshold_paint(model, plan, ground, strip) if plan.profile == "club" else 0
        if masks or tris:
            rows.append({"uid": strip["uid"], "tree_masks": masks, "triangles": tris,
                         "ground_mark": "inferred grass edge marks from mapped width" if tris else None,
                         "input": evidence,
                         "existing_markings": strip["legacy"] is not None})
    if plan.profile == "club":
        rows.extend(apron_rims(model, plan, ground))
    return rows


def fence(model, ground, path, tags, max_length):
    length = min(path.length, max_length)
    if length < 3.9:
        return 0.
    spacing = 3.25
    kind = tags.get("fence_type")
    h = min(2.4, max(.65, metres(tags.get("height")) or (1.55 if kind in ("chain_link", "metal") else 1.12)))
    post_width = .108 if kind in ("wood", "split_rail", "post_and_rail") else .083
    rails = (.18, .48, .83) if kind not in ("barbed_wire", "wire", "chain_link") else (.34, .62, .93)
    gate = kind in ("wood", "split_rail", "post_and_rail")
    tint = STEEL if kind in ("chain_link", "metal", "wire") else WOOD
    post_count = max(1, ceil(length / spacing))
    posts = [path.interpolate(length * j / post_count).coords[0] for j in range(post_count + 1)]
    for p in posts:
        at = ground.mesh(*p)
        members.beam(model, z(p, at - .16), z(p, at + h), post_width, tint, d=post_width, lod=CLOSE, tile=RENDER)
    for a, b in zip(posts, posts[1:]):
        if lens(a, b) > 4.1:
            continue
        ha, hb = ground.mesh(*a), ground.mesh(*b)
        for r in rails:
            d = .071 if gate else .035
            members.beam(model, z(a, ha + h * r), z(b, hb + h * r), d, tone(tint, .88),
                         d=.062 if gate else .038, lod=CLOSE, tile=RENDER)
    return length


def wall(model, ground, path, tags, limit):
    allotted = min(path.length, limit)
    intervals = ceil(allotted / 4.6)
    if not intervals:
        return 0.
    mapped_h = metres(tags.get("height"))
    height = min(2.1, mapped_h or 1.03)
    stone = (155, 150, 136)
    nodes = [path.interpolate(allotted * i / intervals).coords[0] for i in range(intervals + 1)]
    for p, q in zip(nodes, nodes[1:]):
        a = ground.mesh(*p)
        b = ground.mesh(*q)
        centre = between(p, q, .5)
        angle = atan2(q[1] - p[1], q[0] - p[0])
        box = fabric.quad(centre, angle, lens(p, q) + .03, .34)
        h0, h1 = a + height, b + height
        floors = (a - .22, b - .22, b - .22, a - .22)
        tops = (h0, h1, h1, h0)
        for i in range(4):
            j = (i + 1) % 4
            model.wall(box[i], box[j], (floors[i], floors[j]), (tops[i], tops[j]), stone, fabric.FLINT, CLOSE)
        model.face([z(x, h) for x, h in zip(box, tops)], tone(stone, 1.1), fabric.FLINT, CLOSE)
    return allotted


def sock(model, ground, p, tags):
    base = ground.mesh(*p)
    length = min(7.2, max(3.0, metres(tags.get("height")) or 4.4))
    high = base + length
    members.beam(model, z(p, base - .12), z(p, high), .122, STEEL, d=.122, lod=CLOSE, sides=6, tile=ZINC)
    at = (p[0] + .37, p[1])
    members.beam(model, z(p, high), z(at, high), .065, STEEL, d=.067, lod=CLOSE, sides=6)
    # Relaxed cloth hangs almost vertically and carries no fixed heading.
    t = (at[0] + .055, at[1] - .036)
    for i in range(4):
        ta, tb = i / 4., (i + 1.) / 4.
        r0, r1 = .235 - .151 * ta, .235 - .151 * tb
        a = members.circle((t[0] + .075 * ta, t[1]), r0, sides=8, angle=.12 * ta)
        b = members.circle((t[0] + .075 * tb, t[1]), r1, sides=8, angle=.12 * tb)
        for j in range(8):
            k = (j + 1) % 8
            rgb = (222, 105, 65) if i % 2 == 0 else (216, 216, 201)
            model.face([z(a[k], high - 1.62 * ta), z(a[j], high - 1.62 * ta),
                        z(b[j], high - 1.62 * tb), z(b[k], high - 1.62 * tb)], rgb, RENDER, CLOSE)
    return length


def gate_axis(g, records, plan):
    fence_edges = [p for _uid, tags, p in records
                   if p.geom_type == "LineString" and tags.get("barrier") in ("fence", "wall") and p.dwithin(g, 6.)]
    if not fence_edges and plan.exterior.dwithin(g, 3.4):
        fence_edges = list(line_parts(plan.exterior.intersection(g.buffer(8.))))
    segments = []
    for record in fence_edges:
        loop = list(record.coords)
        segments.extend((a, b) for a, b in zip(loop, loop[1:]) if lens(a, b) > 1.)
    if not segments:
        return None
    a, b = min(segments, key=lambda ends: sh.LineString(ends).distance(g))
    return atan2(b[1] - a[1], b[0] - a[0])


def gate(model, ground, p, angle, tags):
    width = 3.2 if tags.get("barrier") in ("gate", "swing_gate") else 3.9
    a, b, _, _ = fabric.quad(p, angle, width, .12)
    t, h = ground.mesh(*a), ground.mesh(*b)
    alt = max(t, h)
    if abs(h - t) > .48:
        return False
    palette = WOOD if tags.get("material") in ("wood", "timber") else STEEL
    rail_w = .092 if palette == WOOD else .063
    for pos, base in ((a, t), (b, h)):
        members.beam(model, z(pos, base - .15), z(pos, alt + 1.22), .145, palette, d=.145, lod=CLOSE, tile=ZINC)
    for k in (.24, .57, .92, 1.13):
        members.beam(model, z(a, alt + k), z(b, alt + k), rail_w, palette, d=.085, lod=CLOSE, tile=ZINC)
    members.beam(model, z(a, alt + .22), z(b, alt + 1.13), rail_w, tone(palette, .91), d=.09, lod=CLOSE)
    return True


def perimeter_details(model, ground, plan, legacy, entries):
    if plan.place_only:
        return []
    spent = 0.
    audits = []
    features = [f for f in plan.features if f["site_role"] in ("clubhouse", "hangar", "candidate_clubhouse", "windsock")]
    near_club = union(f["geometry"].buffer(95.) for f in features)
    section = plan.exterior.buffer(9.5).intersection(plan.location["search_extent"]) if not plan.exterior.is_empty else sh.GeometryCollection()
    optional = near_club.intersection(plan.bounds.buffer(12.))
    zone = section.union(optional)
    blocked = union((plan.safety.buffer(2.), plan.movement.buffer(1.2), plan.built.buffer(1.5), legacy.maintained))
    # Prefer the physical lines nearest a building or apron for the small
    # close range budget and allow openings at mapped gates.
    gate_cues = union(p.buffer(2.2) for uid, tags, p in entries if p.geom_type == "Point" and tags.get("barrier") in (
        "gate", "entrance", "lift_gate", "swing_gate"))
    seen = set()
    for uid, tags, g in sorted(entries, key=lambda r: (max(0., near_club.distance(r[2])), r[0], -r[2].length)):
        if g.geom_type != "LineString" or not g.intersects(zone):
            continue
        barrier = tags.get("barrier")
        if barrier not in ("wall", "fence") or spent >= 187.:
            continue
        clipped = g.intersection(zone).difference(blocked.union(gate_cues))
        for line in line_parts(clipped.simplify(.34, preserve_topology=True)):
            if line.length < 4. or not plan.safe_detail(line.buffer(.53)):
                continue
            line = line.segmentize(4.)
            key = (uid, tuple(round(v, 1) for v in line.bounds))
            if key in seen:
                continue
            seen.add(key)
            remaining = min(187. - spent, 84.)
            if remaining < 4.:
                break
            length = (wall if barrier == "wall" else fence)(model, ground, line, tags, remaining)
            spent += length
            audits.append({"uid": uid, "kind": barrier, "length_m": round(length, 1), "evidence": "mapped perimeter"})
    for r in plan.features:
        p = r["geometry"]
        if r["site_role"] != "windsock" or r["state"] or p.geom_type != "Point" or legacy.marker_near(p):
            continue
        if not plan.safe_detail(p.buffer(1.4)) or not plan.bounds.buffer(15.).covers(p):
            continue
        height = sock(model, ground, p.coords[0], r["tags"])
        audits.append({"uid": r["uid"], "kind": "windsock", "height_m": round(height, 2),
                       "bn": [round(p.x, 2), round(p.y, 2)], "evidence": "mapped mast with relaxed windsock"})
    gates = []
    for uid, tags, p in sorted(entries, key=lambda row: (near_club.distance(row[2]), row[0])):
        if p.geom_type != "Point" or tags.get("barrier") not in ("gate", "lift_gate", "swing_gate"):
            continue
        if len(gates) >= 3 or any(g.dwithin(p, 13.) for g in gates):
            continue
        if not p.dwithin(zone, 8.) or not plan.safe_detail(p.buffer(2.45)):
            continue
        direction = gate_axis(p, entries, plan)
        if direction is not None and gate(model, ground, p.coords[0], direction, tags):
            gates.append(p)
            audits.append({"uid": uid, "kind": "gate", "evidence": "mapped anchor aligned to adjacent fence or perimeter"})
    seen.clear()
    for uid, tags, g in entries:
        if tags.get("aeroway") not in ("guidance_line", "runway_marking") or uid in seen:
            continue
        if g.geom_type != "LineString" or not 3. <= g.length <= 125. or len(audits) > 45:
            continue
        if tags.get("aeroway") == "runway_marking" and (plan.runway.is_empty or not plan.runway.buffer(1.).covers(g)):
            continue
        if any(s["legacy"] is not None and s["geometry"].distance(g) < 60. for s in plan.strips):
            continue
        if tags.get("aeroway") == "guidance_line" and not plan.movement.buffer(2.).covers(g):
            continue
        triangles = draw_skin(model, ground, g.buffer(.14, cap_style="flat").difference(plan.built), PAINT)
        if triangles:
            seen.add(uid)
            audits.append({"uid": uid, "kind": "ground_mark", "triangles": triangles, "evidence": "mapped marking line"})
    return audits
