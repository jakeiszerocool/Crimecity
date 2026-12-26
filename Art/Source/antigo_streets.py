"""Street corners: stop signs, traffic lights, crosswalks and stop lines, plus manholes, drains and worn patches.

Corners come from the mapped roads. Which corners have lights or signs is a guess, not a record of the real ones.
"""
import math
import random

from shapely.geometry import LineString, Point
from shapely.prepared import prep

import antigo_town as town

MARKS = []  # (material, corner points): paint and iron laid on the road


def slab(at, d, along, over, mat, z=0.014):
    """A flat rectangle: along runs with d, over runs across it."""
    n = (-d[1], d[0])
    MARKS.append((mat, [(at[0] + d[0] * a + n[0] * b, at[1] + d[1] * a + n[1] * b, z) for a, b in ((along[0], over[0]), (along[1], over[0]), (along[1], over[1]), (along[0], over[1]))]))


def disc(x, y, r, mat, z=0.015):
    MARKS.append((mat, [(x + r * math.cos(math.tau * i / 12), y + r * math.sin(math.tau * i / 12), z) for i in range(12)]))


def corners(roads):
    """Every place where three or more road ends meet: {point: [(direction, width, kind, length)]}."""
    out = {}
    for line, w, kind in roads:
        q = list(line.coords)
        for i, a in enumerate(q):
            for j in (i - 1, i + 1):
                if 0 <= j < len(q):
                    L = math.dist(a, q[j])
                    if L > 0.5:
                        out.setdefault(a, []).append((((q[j][0] - a[0]) / L, (q[j][1] - a[1]) / L), w, kind, L))
    return {k: v for k, v in out.items() if len(v) > 2}


def plan(roads, pave, prints, central, limits, spots):
    """Works out every corner. Adds signs and lights to spots, and paint to MARKS."""
    MARKS.clear()
    own = random.Random(45)
    road = prep(pave.buffer(0.25))
    solid = prep(town.unary_union([g for g, _ in prints]).buffer(0.8))
    core = town.CORE.buffer(12)
    big = lambda k: k in ("trunk", "prim")
    for (x, y), arms in corners(roads).items():
        if core.contains(Point(x, y)) or not limits.buffer(-20).contains(Point(x, y)):
            continue
        arms = [a for a in arms if a[1] >= 8]  # alleys get no signs or crosswalks
        if len(arms) < 3:
            continue
        wide = max(a[1] for a in arms)
        lights = len(arms) > 3 and sum(big(a[2]) for a in arms) >= 2
        downtown = central.contains(Point(x, y))
        main = sorted(arms, key=lambda a: (big(a[2]), a[1]), reverse=True)
        # At a side street, the road that carries straight on does not stop.
        through = [] if len(arms) > 3 and not any(big(a[2]) for a in arms) and own.random() < 0.4 else straight(main)
        for arm in arms:
            d, w, kind, L = arm
            if w < 8 or L < 14:
                continue
            across = max([a[1] for a in arms if abs(a[0][0] * d[1] - a[0][1] * d[0]) > 0.5] or [wide]) / 2
            stops = lights or arm not in through
            p = (x + d[0] * across, y + d[1] * across)
            if downtown or lights:
                n = int(w // 1.2)
                for i in range(n):  # wide bars across the road
                    b = -w / 2 + w * (i + 0.5) / n
                    if stops or lights:
                        slab(p, d, (1.6, 4.0), (b - 0.28, b + 0.28), "RoadPaint")
            if stops:
                slab(p, d, (5.0, 5.45), (0.25, w / 2 - 0.35), "RoadPaint")  # the lane that faces the corner
                side = w / 2 + 1.5
                s = (p[0] + d[0] * 5 - d[1] * side, p[1] + d[1] * 5 + d[0] * side)
                face = math.degrees(math.atan2(d[1], d[0])) - 90
                if not lights and not road.contains(Point(s)) and not solid.contains(Point(s)):
                    spots.append(("StopSign", *s, town.CURB, face, 1, 1, 1))
            if lights:  # a pole on the far left corner of each approach, with its arm over the road
                side = w / 2 + 1.7
                s = (x - d[0] * (across + 1.8) - d[1] * side, y - d[1] * (across + 1.8) + d[0] * side)
                if not road.contains(Point(s)) and not solid.contains(Point(s)):
                    spots.append(("TrafficLight", *s, town.CURB, math.degrees(math.atan2(-d[0], d[1])), 1, 1, 1))
        if downtown:
            disc(x + own.uniform(-1.5, 1.5), y + own.uniform(-1.5, 1.5), 0.38, "MetalDark")
    inside = prep(limits.buffer(-10))
    for line, w, kind in roads:  # patches, sealed cracks, drains and lane edges between corners
        if w < 8 or line.length < 30:
            continue
        for g in getattr(line.difference(core), "geoms", [line.difference(core)]):
            if g.geom_type != "LineString" or g.length < 30:
                continue
            t = own.uniform(12, 40)
            while t < g.length - 8:
                a, b = g.interpolate(t), g.interpolate(t + 1)
                d = (b.x - a.x, b.y - a.y)
                m = math.hypot(*d) or 1
                d = (d[0] / m, d[1] / m)
                if inside.contains(a):
                    roll = own.random()
                    o = own.uniform(-w / 2 + 1.6, w / 2 - 1.6)
                    if roll < 0.35:
                        k, v = own.uniform(0.8, 3.2), own.uniform(0.5, 1.2)
                        slab((a.x, a.y), d, (-k, k), (o - v, o + v), "Lot", 0.006)
                    elif roll < 0.75:
                        k = own.uniform(2, 7)
                        slab((a.x, a.y), d, (-k, k), (o - 0.04, o + 0.04), "Tire", 0.007)
                    elif central.contains(a):
                        if own.random() < 0.5:
                            disc(a.x - d[1] * o, a.y + d[0] * o, 0.36, "MetalDark", 0.008)
                        else:
                            slab((a.x, a.y), d, (-0.45, 0.45), (w / 2 - 0.42, w / 2 - 0.05), "MetalDark", 0.008)
                t += own.uniform(28, 70)
        if big(kind):
            edge_lines(line.difference(core), w)
    print(len(MARKS), "road marks")


def straight(arms):
    """The two arms that best carry straight on through a corner, biggest roads first."""
    for i, a in enumerate(arms):
        for b in arms[i + 1:]:
            if a[0][0] * b[0][0] + a[0][1] * b[0][1] < -0.85:
                return [a, b]
    return arms[:2]


def edge_lines(line, w):
    """White lines along both sides of a highway."""
    for g in getattr(line, "geoms", [line]):
        if g.geom_type != "LineString":
            continue
        for a, b in zip(g.coords, list(g.coords)[1:]):
            L = math.dist(a, b)
            if L < 24:
                continue
            d = ((b[0] - a[0]) / L, (b[1] - a[1]) / L)
            for i in range(math.ceil((L - 20) / 40)):
                s, e = 10 + i * 40, min(L - 10, 10 + (i + 1) * 40)
                for o in (-w / 2 + 0.7, w / 2 - 0.82):
                    slab(a, d, (s, e), (o, o + 0.12), "RoadPaint", 0.011)


def draw(r, x0, y0, size):
    """Lays the marks whose first corner falls in this map square."""
    for mat, q in MARKS:
        if x0 <= q[0][0] < x0 + size and y0 <= q[0][1] < y0 + size:
            tile = r.MATS[mat][1] or 1
            r.face(q, [(a / tile, b / tile) for a, b, _ in q], mat)


def things(Part):
    p = Part("StopSign")  # faces +Y
    p.tube((0, -0.03, 0), (0, -0.03, 2.95), 0.03, "MetalSteel", sides=8)
    ring = lambda r: [(r * math.cos(math.tau * (i + 0.5) / 8), 2.6 + r * math.sin(math.tau * (i + 0.5) / 8)) for i in range(8)]
    town.profile(p, ring(0.41), 0.0, 0.012, "PaintWhite")
    town.profile(p, ring(0.38), 0.012, 0.018, "PaintRed")
    town.profile(p, ring(0.41), -0.008, 0.0, "MetalSteel")
    p.text("STOP", 0, 0.02, 2.6, 0.34, "PaintWhite", 0.004)
    p.done()
