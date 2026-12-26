"""Puts up every measured house, garage, shed and small shop from antigo_survey.json at its real spot.

The outline, the height, the roof's shape and the roof's color are real. Nobody has measured the walls, so siding,
windows and doors are made up, by rules: steep roofs get old-house windows, low ones ranch windows, doors face
the street, and garage doors face the pavement.
"""
import math
import random

import numpy as np
from shapely.geometry import Point

SIDING = (("SidingWhite", 9), ("SidingCream", 5), ("SidingGrey", 5), ("SidingTan", 5), ("SidingSage", 2), ("SidingSky", 3), ("SidingBrown", 2), ("SidingYellow", 2), ("SidingRed", 1), ("SidingSlate", 3), ("SidingGreen", 1))
BRICKS = (("BrickRed", 3), ("BrickBrown", 2), ("PaleTan", 2))
def night_pane(x, y, z, early=30, late=5):
    """Which glass a window gets: some light up in the evening, a few burn all night. Depends only on where the window is."""
    k = (round(x * 7) * 73856093 ^ round(y * 7) * 19349663 ^ round(z * 7) * 83492791) % 1009 * 100 // 1009
    return "NightLate" if k < late else "NightEarly" if k < late + early else "PaneDark"


METAL = (("RibWhite", 4), ("SidingTan", 3), ("RibSteel", 2), ("SidingGrey", 2), ("SidingWhite", 2), ("SidingGreen", 1), ("SidingRed", 1), ("SidingBrown", 1))
DOORS = ("PaintMaroon", "PaintNavy", "Wood", "PaintWhite", "PaintGreen", "PaintBrown", "PaintBlack", "PaintRed")
SHUTTERS = ("PaintBlack", "PaintNavy", "PaintGreen", "PaintMaroon", "PaintBrown")


def materials(textured, plain):
    for name, tint in {"Brown": (0.33, 0.24, 0.17), "Yellow": (0.78, 0.66, 0.36), "Red": (0.36, 0.07, 0.05), "Slate": (0.30, 0.34, 0.39), "Green": (0.17, 0.27, 0.20)}.items():
        textured("Siding" + name, "Siding", 1.0, tint)


def pick(own, table):
    return own.choices([n for n, _ in table], [w for _, w in table])[0]


class Home:
    """One building, drawn into r. Works in the building's own turned frame: u along it, v across it."""

    def __init__(self, r, shape, record, toward, paved, blocked, roof, trade=None, paint=None):
        self.r, self.trade, self.paint, self.paved, self.blocked, self.roof = r, trade, paint, paved, blocked, roof
        c = shape.centroid
        self.own = random.Random(round(c.x * 10) * 7919 + round(c.y * 10))
        turn, rects = record[1], [list(q) for q in record[2]]
        if turn is None or not rects:  # built after the survey, or hidden from it by trees
            box = np.array(shape.minimum_rotated_rectangle.exterior.coords)
            e = max(box[1:3] - box[:2], key=lambda q: math.hypot(*q))
            turn = math.atan2(e[1], e[0]) % math.pi
        self.c, self.s = math.cos(turn), math.sin(turn)
        if not rects:
            uv = [self.local(x, y) for x, y in shape.exterior.coords]
            u0, v0, u1, v1 = min(q[0] for q in uv), min(q[1] for q in uv), max(q[0] for q in uv), max(q[1] for q in uv)
            rects = [[u0, v0, u1, v1, "u", 2.7, 2.7 + 0.21 * (v1 - v0)]]
        for q in rects:
            q[5] = max(1.9, q[5])
            q[6] = max(q[5], q[6])
            if q[6] - q[5] < 0.3:
                q[4] = "flat"
            if q[4] == "flat":
                q[6] = q[5]
        self.rects = rects
        size = lambda q: (q[2] - q[0]) * (q[3] - q[1])
        self.main = max(rects, key=lambda q: size(q) * min(q[6], 6))
        t = math.radians(toward)
        d = (math.cos(t) * self.c + math.sin(t) * self.s, -math.cos(t) * self.s + math.sin(t) * self.c)
        self.front = max(range(4), key=lambda k: NORMAL[k][0] * d[0] + NORMAL[k][1] * d[1])
        self.homelike = trade in (None, "church")
        self.small = trade is None and shape.area < 75 and self.main[5] < 3.9
        slope = (self.main[6] - self.main[5]) / max(1.0, self.across(self.main) / 2)
        self.old = slope > 0.55 or self.main[5] > 4.6
        self.area, self.door, self.drive = shape.area, None, None
        self.wall = pick(self.own, BRICKS) if self.own.random() < (0.05 if self.old else 0.16) else pick(self.own, SIDING)
        self.shutters = self.own.choice(SHUTTERS) if self.own.random() < 0.3 else None
        self.trim = "PaintWhite" if self.wall != "SidingWhite" or self.own.random() < 0.7 else self.own.choice(("PaintGreen", "PaintBrown", "MetalDark"))
        self.paint_door = self.own.choice(DOORS)
        self.lift = self.own.choice(("PaintWhite", "PaintWhite", "PaintWhite", "PaintCream", "PaintBrown"))
        if trade == "works":
            self.wall = pick(self.own, METAL)
            self.trim = "MetalWhite" if self.wall != "RibWhite" else self.own.choice(("MetalSteel", "MetalDark", "PaintWhite"))
        elif trade == "church":
            self.wall, self.shutters = pick(self.own, BRICKS + (("SidingWhite", 3),)), None

    # ---------- the frame ----------
    def local(self, x, y):
        return x * self.c + y * self.s, -x * self.s + y * self.c

    def at(self, u, v):
        return u * self.c - v * self.s, u * self.s + v * self.c

    @staticmethod
    def across(q):
        """Width under the ridge."""
        return (q[3] - q[1]) if q[4] == "u" else (q[2] - q[0]) if q[4] == "v" else min(q[2] - q[0], q[3] - q[1])

    def side(self, q, k, out=0.0):
        """One side of a rectangle, as two corners with the outside on the right."""
        a, b, c, d = q[0] - out, q[1] - out, q[2] + out, q[3] + out
        return (((a, b), (c, b)), ((c, b), (c, d)), ((c, d), (a, d)), ((a, d), (a, b)))[k]

    def beside(self, q, k):
        """The taller part this side leans on, and how much of the side it covers."""
        (a0, b0), (a1, b1) = self.side(q, k, 0.45)
        best = (0.0, None)
        for o in self.rects:
            if o is q or (o[6], self.size(o)) < (q[6], self.size(q)):
                continue
            n = sum(o[0] - 0.3 < a0 + (a1 - a0) * f < o[2] + 0.3 and o[1] - 0.3 < b0 + (b1 - b0) * f < o[3] + 0.3 for f in (0.12, 0.3, 0.5, 0.7, 0.88)) / 5
            if n > best[0]:
                best = (n, o)
        return best

    @staticmethod
    def size(q):
        return (q[2] - q[0]) * (q[3] - q[1])

    def hidden(self, q, u, v, z):
        """True where another part of the house, or a neighbor, stands in front of the wall."""
        for o in self.rects:
            if o is not q and o not in self.porches and o[0] < u < o[2] and o[1] < v < o[3] and o[5] > z - 0.4:
                return True
        return self.blocked(*self.at(u, v))

    # ---------- drawing ----------
    def box(self, u0, u1, v0, v1, z0, z1, mat, top=None):
        q = [self.at(u0, v0), self.at(u1, v0), self.at(u1, v1), self.at(u0, v1)]
        for k in range(4):
            self.r.wall(q[k], q[(k + 1) % 4], z0, z1, mat)
        t = self.r.MATS[top or mat][1]
        self.r.face([(*p, z1) for p in q], [(p[0] / t, p[1] / t) for p in q], top or mat)

    def lid(self, q, z, mat, thick=0.18):
        """A flat roof with its edge."""
        c = [self.at(*p) for p in ((q[0], q[1]), (q[2], q[1]), (q[2], q[3]), (q[0], q[3]))]
        t = self.r.MATS[mat][1]
        self.r.face([(*p, z) for p in c], [(p[0] / t, p[1] / t) for p in c], mat)
        self.r.face([(*p, z - thick) for p in c[::-1]], [(p[0], p[1]) for p in c[::-1]], self.trim)
        for k in range(4):
            self.r.wall(c[k], c[(k + 1) % 4], z - thick, z, self.trim)

    def cap(self, q, kind, eave, top, grow):
        """The pitched roof. grow is how far each end of the ridge runs on into a taller part."""
        r, t = self.r, self.r.MATS[self.roof][1]
        if kind == "u":
            L0, L1, w0, w1, P = q[0] - grow[0], q[2] + grow[1], q[1], q[3], lambda a, b, z: (*self.at(a, b), z)
        else:
            L0, L1, w0, w1, P = q[1] - grow[0], q[3] + grow[1], -q[2], -q[0], lambda a, b, z: (*self.at(-b, a), z)
        m, run = (w0 + w1) / 2, math.hypot((w1 - w0) / 2, top - eave)
        planes = [[P(L0, w0, eave), P(L1, w0, eave), P(L1, m, top), P(L0, m, top)], [P(L1, w1, eave), P(L0, w1, eave), P(L0, m, top), P(L1, m, top)]]
        for pts in planes:
            uv = [(L0 / t, 0), (L1 / t, 0), (L1 / t, run / t), (L0 / t, run / t)]
            r.face(pts, uv, self.roof)
            under = [(x, y, z - 0.16) for x, y, z in pts]
            r.face(under[::-1], [(0, 0)] * 4, self.trim)
            for i, j in ((0, 1), (1, 2), (3, 0)):
                r.face([under[i], under[j], pts[j], pts[i]], [(0, 0)] * 4, self.trim)

    def hip(self, q, eave, top):
        r, t = self.r, self.r.MATS[self.roof][1]
        long_u = q[2] - q[0] >= q[3] - q[1]
        h = min(q[2] - q[0], q[3] - q[1]) / 2
        mu, mv = (q[0] + q[2]) / 2, (q[1] + q[3]) / 2
        a, b = ((q[0] + h, mv), (q[2] - h, mv)) if long_u else ((mu, q[1] + h), (mu, q[3] - h))
        c = [(q[0], q[1]), (q[2], q[1]), (q[2], q[3]), (q[0], q[3])]
        run = math.hypot(h, top - eave)
        faces = ((c[0], c[1], b, a), (c[1], c[2], b), (c[2], c[3], a, b), (c[3], c[0], a)) if long_u else ((c[0], c[1], a), (c[1], c[2], b, a), (c[2], c[3], b), (c[3], c[0], a, b))
        for f in faces:
            L = math.dist(f[0], f[1])
            d = ((f[1][0] - f[0][0]) / L, (f[1][1] - f[0][1]) / L)
            flat = [((p[0] - f[0][0]) * d[0] + (p[1] - f[0][1]) * d[1]) / t for p in f]
            if len(f) == 4 and math.dist(f[2], f[3]) < 0.05:
                f, flat = f[:3], flat[:3]
            r.face([(*self.at(*p), eave if i < 2 else top) for i, p in enumerate(f)], [(x, 0 if i < 2 else run / t) for i, x in enumerate(flat)], self.roof)
            r.wall(self.at(*f[0]), self.at(*f[1]), eave - 0.16, eave, self.trim)
        r.face([(*self.at(*p), eave - 0.16) for p in c[::-1]], [(0, 0)] * 4, self.trim)

    def pane(self, at, s, w, z0, z1, bars=True, shutters=False, frame=None):
        r, frame = self.r, frame or self.trim
        r.wall(at(s - w / 2 - 0.09), at(s + w / 2 + 0.09), z0 - 0.1, z1 + 0.09, frame, 0.03)
        r.wall(at(s - w / 2), at(s + w / 2), z0, z1, night_pane(*at(s), z0), 0.05)
        if bars and w < 1.35:
            r.wall(at(s - w / 2), at(s + w / 2), (z0 + z1) / 2 - 0.025, (z0 + z1) / 2 + 0.025, frame, 0.07)
        elif bars:
            for k in ((0,) if w < 1.9 else (-1, 1)):
                r.wall(at(s + k * w * 0.25 - 0.03), at(s + k * w * 0.25 + 0.03), z0, z1, frame, 0.07)
        if shutters:
            for k in (-1, 1):
                m = s + k * (w / 2 + 0.09 + 0.19)
                r.wall(at(m - 0.17), at(m + 0.17), z0 - 0.08, z1 + 0.08, self.shutters, 0.045)

    def entry(self, at, s, porch=False):
        r = self.r
        r.wall(at(s - 0.6), at(s + 0.6), 0.32, 2.52, self.trim, 0.03)
        r.wall(at(s - 0.47), at(s + 0.47), 0.36, 2.4, self.paint_door, 0.05)
        r.wall(at(s - 0.27), at(s + 0.27), 1.45, 2.2, "PaneDark", 0.06)
        r.wall(at(s + 0.33), at(s + 0.40), 1.28, 1.36, "Chrome", 0.08)
        if not porch:
            r.block(at(s - 0.85), at(s + 0.85), 0, 1.15, 0, 0.34, "Concrete")
            r.block(at(s - 0.6), at(s + 0.6), 1.15, 1.5, 0, 0.17, "Concrete")

    def garage(self, at, s, w, high):
        r, top = self.r, min(2.2, high - 0.25)
        r.wall(at(s - w / 2 - 0.12), at(s + w / 2 + 0.12), 0, top + 0.12, self.trim, 0.03)
        r.wall(at(s - w / 2), at(s + w / 2), 0.02, top, self.lift, 0.05)
        for k in (1, 2, 3):
            r.wall(at(s - w / 2), at(s + w / 2), top * k / 4 - 0.012, top * k / 4 + 0.012, "Shade", 0.06)
        if self.own.random() < 0.5:
            n = 4 if w > 3.5 else 2
            for i in range(n):
                m = s + w * ((i + 0.5) / n - 0.5)
                r.wall(at(m - w / n * 0.36), at(m + w / n * 0.36), top * 0.79, top * 0.94, "PaneDark", 0.06)

    # ---------- the building ----------
    def is_porch(self, q):
        """A low, shallow roof against a taller part is a porch roof on posts."""
        if q is self.main or q[5] > 3.5 or q[6] - q[5] > 1.4 or min(q[2] - q[0], q[3] - q[1]) > 3.4 or self.size(q) > 34:
            return False
        lean = [k for k in range(4) if self.beside(q, k)[0] >= 0.6]
        return bool(lean) and (self.front not in lean) and (q[4] == "flat" or self.own.random() < 0.6)

    def paved_ahead(self, a, b, n, lo=0.0, hi=1.0, reach=1.8):
        L = math.dist(a, b)
        return sum(self.paved(*self.at(a[0] + (b[0] - a[0]) * f + n[0] * reach, a[1] + (b[1] - a[1]) * f + n[1] * reach)) for f in (lo + (hi - lo) * x for x in (0.25, 0.5, 0.75))) / 3 if L > 0 else 0

    def build(self):
        self.porches = []
        if not self.small and not self.trade:
            self.porches = [q for q in self.rects if self.is_porch(q)]
        doors = []
        for q in self.rects:
            if q not in self.porches:
                doors += self.part(q)
        self.fit_doors(doors)
        for q in self.porches:
            self.porch(q)
        if not self.small and self.main[4] != "flat" and self.own.random() < (0.5 if self.old else 0.3):
            q = self.main
            f = self.own.uniform(0.25, 0.75)
            u, v = (q[0] + (q[2] - q[0]) * f, (q[1] + q[3]) / 2 + 0.5) if q[4] == "u" else ((q[0] + q[2]) / 2 + 0.5, q[1] + (q[3] - q[1]) * f)
            self.box(u - 0.35, u + 0.35, v - 0.3, v + 0.3, max(0, q[5] - 0.3), q[6] + 0.7, "BrickRed" if self.own.random() < 0.7 else "BrickBrown", "Concrete")
        return self

    def part(self, q):
        """Walls, roof and windows of one rectangle. Returns the walls that could hold a door."""
        r, found = self.r, []
        over = min(0.35, 0.1 * min(q[2] - q[0], q[3] - q[1]))
        lean = [self.beside(q, k) for k in range(4)]
        w = [q[0] + over, q[1] + over, q[2] - over, q[3] - over]
        for k, (part, _) in enumerate(lean):
            if part >= 0.6:
                w[(1, 2, 3, 0)[k]] += (-0.75, 0.75, 0.75, -0.75)[k]
        kind, eave, top = q[4], q[5], q[6]
        half = self.across(q) / 2
        slope = (top - eave) / half if kind != "flat" else 0
        if kind == "flat":
            self.lid(q, eave, "Lot" if self.area > 90 else self.roof)
            high = lambda u, v: eave - 0.1
        elif kind == "hip":
            self.hip(q, eave, top)
            high = lambda u, v: eave - 0.1
        else:
            grow = [0.0, 0.0]
            for i, k in enumerate((3, 1) if kind == "u" else (0, 2)):  # the ridge runs on until it meets the taller roof
                part, o = lean[k]
                if part >= 0.6:
                    deep = (o[2] - o[0]) / 2 if kind == "u" else (o[3] - o[1]) / 2
                    rise = (o[6] - o[5]) / deep if o[4] in ("hip", "v" if kind == "u" else "u") else 0
                    grow[i] = min(deep, max(0.35, (top - o[5]) / rise + 0.1)) if rise > 0.05 and top > o[5] else 0.35
            self.cap(q, kind, eave, top, grow)
            mu, mv = (q[0] + q[2]) / 2, (q[1] + q[3]) / 2
            high = (lambda u, v: top - abs(v - mv) * slope - 0.1) if kind == "u" else (lambda u, v: top - abs(u - mu) * slope - 0.1)
        tile = r.MATS[self.wall][1]
        for k in range(4):
            a, b = self.side(w, k)
            L = math.dist(a, b)
            if lean[k][0] > 0.9 or L < 0.6:
                continue
            A, B, m = self.at(*a), self.at(*b), ((a[0] + b[0]) / 2, (a[1] + b[1]) / 2)
            peak = high(*m)
            if peak > high(*a) + 0.2:  # gable end
                za, zb = high(*a), high(*b)
                r.face([(*A, 0), (*B, 0), (*B, zb), (*self.at(*m), peak), (*A, za)], [(0, 0), (L / tile, 0), (L / tile, zb / tile), (L / 2 / tile, peak / tile), (0, za / tile)], self.wall)
            else:
                r.wall(A, B, 0, high(*a), self.wall)
            r.wall(A, B, 0, 0.36, "Concrete", 0.02)
            if self.wall.startswith("Siding") and not self.small:
                at = self.along(a, b)
                for s0, s1, z in ((0, 0.13, high(*a)), (L - 0.13, L, high(*b))):
                    r.wall(at(s0), at(s1), 0.36, z, self.trim, 0.025)
            found.append((q, k, a, b, L, high))
        return found

    def along(self, a, b):
        L = math.dist(a, b)
        d = ((b[0] - a[0]) / L, (b[1] - a[1]) / L)
        return lambda s: self.at(a[0] + d[0] * s, a[1] + d[1] * s)

    def fit_doors(self, walls):
        """Chooses where the front door and the garage doors go, then fills the rest with windows."""
        n_ = NORMAL
        garage, entry = {}, None
        if self.small:
            if self.area >= 17:
                score = lambda w: self.paved_ahead(w[2], w[3], n_[w[1]]) * 3 + (w[1] == self.front) * 0.8 - (w[4] < 2.9) * 5 - 3 * self.hidden(w[0], *self.ahead(w, 0.5), 1.0)
                best = max(walls, key=score, default=None)
                if best and best[4] >= 2.9:
                    L = best[4]
                    garage[id(best)] = [(L / 2, 4.88 if L > 5.7 else min(2.75, L - 0.6))] if L < 8.6 else [(L * 0.27, 2.75), (L * 0.73, 2.75)]
                    self.drive = self.outside(best, L / 2, 1.0)
        elif not self.trade and self.area < 420:
            for w in walls:  # an attached garage: a low part, or one end of a long house, with a driveway in front
                q, k, a, b, L, high = w
                if k != self.front and not (self.paved_ahead(a, b, n_[k]) == 1 and q is not self.main):
                    continue
                low = q[5] < 3.9
                if q is not self.main and low and L >= 3.2 and 18 < self.size(q) < 85 and self.paved_ahead(a, b, n_[k]) > 0.3 and not self.hidden(q, *self.ahead(w, 0.5), 1.0):
                    garage[id(w)] = [(L / 2, 4.88 if L > 5.7 else min(2.75, L - 0.5))]
                    self.drive = self.outside(w, L / 2, 1.0)
                elif q is self.main and low and L > 14.5:
                    for end, s in ((0, 3.3), (1, L - 3.3)):
                        lo, hi = (0, 5.5 / L) if end == 0 else (1 - 5.5 / L, 1)
                        if self.paved_ahead(a, b, n_[k], lo, hi) > 0.6 and self.paved_ahead(a, b, n_[k], *((0.6, 1.0) if end == 0 else (0, 0.4))) < 0.5 and not self.hidden(q, *self.ahead(w, s / L), 1.0):
                            garage[id(w)] = [(s, 4.88)]
                            self.drive = self.outside(w, s, 1.0)
                            break
                if self.drive:
                    break
        open_walls = [w for w in walls if w[1] == self.front and w[4] > 2.0 and (id(w) not in garage or w[4] > 9)] or [w for w in walls if w[4] > 2.0 and id(w) not in garage]
        porch = next((q for q in self.porches), None)
        if open_walls and not (self.small and self.area < 25):
            def spot(w):
                """The best place for a door on this wall."""
                L = w[4]
                if porch:
                    m = ((porch[0] + porch[2]) / 2, (porch[1] + porch[3]) / 2)
                    s = (m[0] - w[2][0]) * (w[3][0] - w[2][0]) / L + (m[1] - w[2][1]) * (w[3][1] - w[2][1]) / L
                    return min(L - 0.8, max(0.8, s))
                for f in self.own.sample((0.5, 0.35, 0.65, 0.2, 0.8), 5):
                    if not self.hidden(w[0], *self.ahead(w, f), 1.0) and all(abs(f * L - s) > g / 2 + 0.9 for s, g in garage.get(id(w), ())):
                        return min(L - 0.8, max(0.8, f * L))
                return None
            options = [(w, spot(w)) for w in open_walls]
            options = [(w, s) for w, s in options if s is not None]
            near = lambda o: (math.dist(self.outside(o[0], o[1], 1.0), self.at((porch[0] + porch[2]) / 2, (porch[1] + porch[3]) / 2)) if porch else 0) - 0.3 * o[0][4] - 4 * (o[0][0] is self.main)
            if options:
                entry = min(options, key=near)
        if entry and self.homelike:
            w, s = entry
            on_porch = porch is not None and math.dist(self.outside(w, s, 1.0), self.at((porch[0] + porch[2]) / 2, (porch[1] + porch[3]) / 2)) < max(porch[2] - porch[0], porch[3] - porch[1])
            self.entry(self.along(w[2], w[3]), s, on_porch)
            self.door = self.outside(w, s, 0.0) + self.outside(w, s, 1.0)
        for w in walls:
            taken = list(garage.get(id(w), ()))
            for s, g in taken:
                self.garage(self.along(w[2], w[3]), s, g, w[5](*self.ahead(w, 0.02, -0.0)))
            if self.trade == "works":
                self.works(w)
                continue
            if self.trade not in (None, "church") and w[1] == self.front:
                self.shop(w)
                continue
            if entry and entry[0] is w and self.homelike:
                taken.append((entry[1], 1.2))
            self.windows(w, taken)

    def ahead(self, w, f, out=0.6):
        """The point in front of a wall, a fraction f along it."""
        a, b, n = w[2], w[3], NORMAL[w[1]]
        return a[0] + (b[0] - a[0]) * f + n[0] * out, a[1] + (b[1] - a[1]) * f + n[1] * out

    def outside(self, w, s, out):
        return self.at(*self.ahead(w, s / w[4], out))

    def windows(self, w, taken):
        q, k, a, b, L, high = w
        if self.area < 17 or L < 1.7:
            return
        at, own, front = self.along(a, b), self.own, k == self.front
        if self.small:  # one little garage window
            if not taken and own.random() < 0.6 and not self.hidden(q, *self.ahead(w, 0.5), 1.2):
                self.pane(at, L / 2, 0.85, 1.25, 1.95)
            return
        if self.trade == "church":
            tall = min(4.4, high(*a) - 0.9)
            for i in range(int(L // 3.2)):
                s = L * (i + 0.5) / int(L // 3.2)
                if tall > 2 and not any(abs(s - t) < 1.7 for t, _ in taken) and not self.hidden(q, *self.ahead(w, s / L), 1.6):
                    self.pane(at, s, 0.95, 1.3, tall, False)
                    self.r.wall(at(s - 0.42), at(s + 0.42), 1.36, tall - 0.06, own.choice(("GlassBlue", "GlassRuby", "GlassAmber")), 0.06)
            return
        height = lambda s: high(a[0] + (b[0] - a[0]) * s / L, a[1] + (b[1] - a[1]) * s / L)
        for floor in range(4):
            sill = 1.28 + 2.75 * floor
            n = max(1, round(L / (3.0 if self.old else 3.7)))
            for i in range(n):
                s = L * (i + 0.5) / n + (own.uniform(-0.25, 0.25) if n > 1 else 0)
                wide = own.choice((0.85, 0.95, 0.95, 1.6)) if self.old else own.choice((0.95, 1.4, 1.4, 1.9))
                tall = 1.42 if self.old else 1.15
                if front and floor == 0 and not self.old and i == n // 2 and L > 7:
                    wide, tall = 2.5, 1.45  # picture window
                wide = min(wide, L - 0.7)
                if min(height(s - wide / 2 - 0.1), height(s + wide / 2 + 0.1)) < sill + tall + 0.12:
                    if floor and n > 1 and abs(s - L / 2) < 1.3 and height(L / 2) > sill + 1.5:  # attic window under the ridge
                        s, wide, tall = L / 2, 0.8, 1.1
                        if min(height(s - 0.5), height(s + 0.5)) < sill + tall + 0.12:
                            continue
                    else:
                        continue
                if floor == 0 and any(abs(s - t) < g / 2 + wide / 2 + 0.25 for t, g in taken):
                    continue
                if self.hidden(q, *self.ahead(w, s / L), sill) or self.hidden(q, *self.ahead(w, max(0, s - wide / 2) / L), sill) or self.hidden(q, *self.ahead(w, min(L, s + wide / 2) / L), sill):
                    continue
                if not front and own.random() < 0.14:
                    continue
                self.pane(at, s, wide, sill, sill + tall, True, self.shutters and front and wide < 1.7)

    def works(self, w):
        """Metal shed or workshop: roll-up doors on the street side and wherever there is pavement."""
        q, k, a, b, L, high = w
        at, r, z = self.along(a, b), self.r, high(*a)
        n = max(1, int(L // 8.5))
        ahead = self.paved_ahead(a, b, NORMAL[k], reach=3.0)
        for i in range(n):
            s = L * (i + 0.5) / n
            if L < 3 or self.hidden(q, *self.ahead(w, s / L), 1.0):
                continue
            if ahead > 0.6 and z > 2.5 and (k == self.front or self.own.random() < 0.6):
                wide, tall = min(3.7, L - 0.6), min(3.9, z - 0.35)
                r.wall(at(s - wide / 2 - 0.12), at(s + wide / 2 + 0.12), 0, tall + 0.12, "MetalDark", 0.03)
                r.wall(at(s - wide / 2), at(s + wide / 2), 0.03, tall, "MetalSteel" if self.wall != "RibSteel" else "MetalWhite", 0.05)
                for j in range(1, 6):
                    r.wall(at(s - wide / 2), at(s + wide / 2), tall * j / 6 - 0.02, tall * j / 6 + 0.02, "MetalDark", 0.06)
                if L / n > 6.5 and i == 0:
                    self.entry(at, s + wide / 2 + 1.1)
                    self.door = self.outside(w, s + wide / 2 + 1.1, 0.0) + self.outside(w, s + wide / 2 + 1.1, 1.0)
            elif z > 3.2 and self.own.random() < 0.6:
                self.pane(at, s, 1.5, z - 1.5, z - 0.75, True, frame="MetalDark")

    def shop(self, w):
        """The street side of a small business: big glass, a glass door and a blank sign board in the business's colors."""
        q, k, a, b, L, high = w
        at, r = self.along(a, b), self.r
        band, accent = self.paint or (self.own.choice(("PaintNavy", "PaintGreen", "PaintMaroon", "PaintBrown", "PaintBlue", "PaintRed")), "PaintWhite")
        if L < 2.4 or self.hidden(q, *self.ahead(w, 0.5), 1.0):
            return
        n = max(1, int(L // 3.3))
        lintel = min(2.75, high(*a) - 0.75)
        bays = self.trade == "garage"
        for i in range(n):
            s = L * (i + 0.5) / n
            if self.hidden(q, *self.ahead(w, s / L), 1.0):
                continue
            if i == (n - 1 if bays else n // 2):
                r.wall(at(s - 0.6), at(s + 0.6), 0.02, 2.35, "PaintBlack", 0.03)
                r.wall(at(s - 0.5), at(s + 0.5), 0.08, 2.25, "PaneDark", 0.05)
                r.wall(at(s + 0.3), at(s + 0.36), 0.9, 1.3, "Chrome", 0.08)
                if not self.door:
                    self.door = self.outside(w, s, 0.0) + self.outside(w, s, 1.0)
            elif bays:
                self.garage(at, s, min(3.0, L / n - 0.4), high(*a))
            elif self.trade == "bar":
                self.pane(at, s, 1.3, 1.45, 2.3, False)
                r.wall(at(s - 0.35), at(s + 0.35), 1.75, 1.98, ("NeonRed", "NeonBlue", "LampGlow")[i % 3], 0.09)
            elif self.trade == "office":
                self.pane(at, s, min(1.6, L / n - 0.6), 0.95, lintel - 0.2)
            else:
                self.pane(at, s, min(2.6, L / n - 0.45), 0.6, lintel, True, frame="PaintBlack")
        z = high(*a)
        if z > 3.0:
            r.block(at(0.25), at(L - 0.25), 0.02, 0.16, z - 0.72, z - 0.12, band)
            r.wall(at(0.25), at(L - 0.25), z - 0.2, z - 0.12, accent, 0.17)
        else:
            m = min(L - 0.6, 5.0)
            r.block(at(L / 2 - m / 2), at(L / 2 + m / 2), 0.02, 0.14, z - 0.1, z + 0.75, band)

    def porch(self, q):
        """Floor, posts, rails and a flat roof."""
        r = self.r
        self.lid(q, q[5], self.roof, 0.22)
        f = [q[0] + 0.15, q[1] + 0.15, q[2] - 0.15, q[3] - 0.15]
        self.box(f[0], f[2], f[1], f[3], 0, 0.34, "Wood" if self.own.random() < 0.6 else "Concrete")
        rail = self.own.random() < 0.55
        door = self.local(*self.door[:2]) if self.door else None
        for k in range(4):
            if self.beside(q, k)[0] >= 0.6:
                continue
            (a0, b0), (a1, b1) = self.side(f, k)
            L = math.dist((a0, b0), (a1, b1))
            n, d = max(1, round(L / 2.6)), ((a1 - a0) / L, (b1 - b0) / L)
            at = self.along((a0, b0), (a1, b1))
            for i in range(n + 1):
                s = min(L - 0.13, max(0.0, L * i / n - 0.065))
                r.block(at(s), at(s + 0.13), -0.13, 0, 0.34, q[5] - 0.2, self.trim)
            if door is None or k != self.front:
                gap = None
            else:
                gap = (door[0] - a0) * d[0] + (door[1] - b0) * d[1]
                r.block(at(max(0, gap - 0.7)), at(min(L, max(0, gap - 0.7) + 1.4)), 0, 0.35, 0, 0.17, "Concrete")
            if rail:
                for i in range(n):
                    s0, s1 = L * i / n + 0.07, L * (i + 1) / n - 0.07
                    if gap is not None and s0 - 0.5 < gap < s1 + 0.5:
                        continue
                    for z in (0.5, 1.15):
                        r.block(at(s0), at(s1), -0.1, -0.04, z, z + 0.07, self.trim)
                    for j in range(1, int((s1 - s0) / 0.3)):
                        m = s0 + j * 0.3
                        r.wall(at(m - 0.02), at(m + 0.02), 0.57, 1.15, self.trim, -0.05)


NORMAL = ((0, -1), (1, 0), (0, 1), (-1, 0))  # which way each side of a rectangle faces
